/**
 * This is open-source software licensed under the terms of the MIT License.
 *
 * Copyright (c) 2026 Petr Červinka - FortSoft <cervinka@fortsoft.eu>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 **
 * Last modified for version 1.0.0.0
 */

#include "FtpChannel.h"
#include "GopherClient.h"
#include <algorithm>
#include <memory>

static constexpr ULONG MaximumBufferedBytes = 256 * 1024;
static constexpr ULONG StreamFlags = ISC_REQ_SEQUENCE_DETECT
    | ISC_REQ_REPLAY_DETECT
    | ISC_REQ_CONFIDENTIALITY
    | ISC_REQ_ALLOCATE_MEMORY
    | ISC_REQ_STREAM;

/// Binds the channel to a socket and its cancellation flag before any TLS session is established.
FtpChannel::FtpChannel(const SOCKET& connection, const std::atomic_bool& canceled)
        : connection(connection), canceled(canceled) {
    SecInvalidateHandle(&credentials);
    SecInvalidateHandle(&context);
}

/// Releases the channel's security context and buffered data.
FtpChannel::~FtpChannel() {
    Reset();
}

/// Clears the transport state and releases only credentials owned by this channel.
void FtpChannel::Reset() {
    if (SecIsValidHandle(&context)) {
        DeleteSecurityContext(&context);
        SecInvalidateHandle(&context);
    }
    if (SecIsValidHandle(&credentials)) {
        FreeCredentialsHandle(&credentials);
        SecInvalidateHandle(&credentials);
    }
    sharedCredentials = nullptr;
    geminiKey = nullptr;
    pending.clear();
    cursor = 0;
    used = 0;
}

/// Waits for a readable socket and receives data while honoring cancellation.
HRESULT FtpChannel::ReadSocket(char* buffer, int capacity, int& count) const {
    while (!canceled) {
        HRESULT result = NativeSocket::WaitSocket(connection, false, canceled);
        if (FAILED(result)) {
            return result;
        }
        count = recv(connection, buffer, capacity, 0);
        if (count != SOCKET_ERROR) {
            return S_OK;
        }
        int error = WSAGetLastError();
        if (error != WSAEWOULDBLOCK) {
            return HRESULT_FROM_WIN32(error);
        }
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Extends the buffered TLS input until another record can be processed.
HRESULT FtpChannel::ReadEncrypted() {
    if (used == encrypted.size()) {
        if (used >= MaximumBufferedBytes) {
            return SEC_E_INVALID_TOKEN;
        }
        encrypted.resize(used + 32768);
    }
    int count = 0;
    int space = static_cast<int>(encrypted.size() - used);
    HRESULT result = ReadSocket(encrypted.data() + used, space, count);
    if (FAILED(result)) {
        return result;
    }
    if (!count) {
        return HRESULT_FROM_WIN32(ERROR_HANDLE_EOF);
    }
    used += count;
    return S_OK;
}

/// Preserves unconsumed bytes for the next TLS operation.
void FtpChannel::KeepExtra(const SecBuffer& extra) {
    if (extra.BufferType == SECBUFFER_EXTRA && extra.cbBuffer && extra.cbBuffer <= used) {
        memmove(encrypted.data(), encrypted.data() + used - extra.cbBuffer, extra.cbBuffer);
        used = extra.cbBuffer;
    } else {
        used = 0;
    }
}

/// Sends an outgoing handshake token and releases its security buffer.
HRESULT FtpChannel::SendToken(SecBuffer& token) const {
    if (!token.pvBuffer) {
        return S_OK;
    }
    std::string_view bytes(static_cast<const char*>(token.pvBuffer), token.cbBuffer);
    HRESULT result = NativeSocket::SendAll(connection, bytes, canceled);
    FreeContextBuffer(token.pvBuffer);
    return result;
}

/// Starts TLS on a clean channel, optionally sharing credentials with the control connection.
HRESULT FtpChannel::Secure(const std::wstring& host, FtpChannel* control) {
    if (pending.size() != cursor) {
        return SEC_E_INVALID_TOKEN;
    }
    server = host;
    if (control) {
        sharedCredentials = control->sharedCredentials;
    } else {
        SCHANNEL_CRED options = {};
        options.dwVersion = SCHANNEL_CRED_VERSION;
        options.dwFlags = SCH_CRED_AUTO_CRED_VALIDATION | SCH_CRED_NO_DEFAULT_CREDS | SCH_USE_STRONG_CRYPTO
            | SCH_CRED_REVOCATION_CHECK_CHAIN_EXCLUDE_ROOT;
        if (geminiKey) {
            options.dwFlags = SCH_CRED_MANUAL_CRED_VALIDATION | SCH_CRED_NO_DEFAULT_CREDS
                | SCH_USE_STRONG_CRYPTO;
        }
        wchar_t provider[] = UNISP_NAME_W;
        SECURITY_STATUS status = AcquireCredentialsHandleW(nullptr, provider, SECPKG_CRED_OUTBOUND, nullptr,
            &options, nullptr, nullptr, &credentials, nullptr);
        if (status != SEC_E_OK) {
            return status;
        }
        sharedCredentials = &credentials;
    }
    return Handshake(true);
}

/// Exchanges TLS handshake records and retains any bytes following the handshake.
HRESULT FtpChannel::Handshake(bool initial) {
    bool incomplete = false;
    ULONGLONG start = GetTickCount64();
    while (!canceled) {
        if (GetTickCount64() - start >= NetworkTimeout) {
            return HRESULT_FROM_WIN32(WSAETIMEDOUT);
        }
        if (!initial && (!used || incomplete)) {
            HRESULT result = ReadEncrypted();
            if (FAILED(result)) {
                return result;
            }
        }
        SecBuffer input[2] = {};
        input[0] = SecBuffer{ used, SECBUFFER_TOKEN, encrypted.data() };
        SecBufferDesc incoming = { SECBUFFER_VERSION, ARRAYSIZE(input), input };
        SecBuffer token = { 0, SECBUFFER_TOKEN, nullptr };
        SecBufferDesc outgoing = { SECBUFFER_VERSION, 1, &token };
        ULONG attributes = 0;
        SECURITY_STATUS status = InitializeSecurityContextW(sharedCredentials, initial ? nullptr : &context,
            server.data(), StreamFlags, 0, SECURITY_NATIVE_DREP, initial ? nullptr : &incoming, 0, &context,
            &outgoing, &attributes, nullptr);
        HRESULT result = SendToken(token);
        if (FAILED(result)) {
            return result;
        }
        initial = false;
        incomplete = status == SEC_E_INCOMPLETE_MESSAGE;
        if (incomplete) {
            continue;
        }
        if (status != SEC_E_OK && status != SEC_I_CONTINUE_NEEDED) {
            if (FAILED(status)) {
                return status;
            }
            return SEC_E_UNSUPPORTED_FUNCTION;
        }
        KeepExtra(input[1]);
        if (status == SEC_E_OK) {
            if (!(attributes & ISC_RET_CONFIDENTIALITY)) {
                return SEC_E_SECURITY_QOS_FAILED;
            }
            if (geminiKey) {
                result = VerifyGeminiKey();
                if (FAILED(result)) {
                    return result;
                }
            }
            return QueryContextAttributesW(&context, SECPKG_ATTR_STREAM_SIZES, &sizes);
        }
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Writes the complete payload, encrypting it in records when TLS is active.
HRESULT FtpChannel::Send(std::string_view bytes) {
    if (!sharedCredentials) {
        return NativeSocket::SendAll(connection, bytes, canceled);
    }
    if (!sizes.cbMaximumMessage) {
        return SEC_E_INVALID_HANDLE;
    }
    while (!bytes.empty()) {
        ULONG size = static_cast<ULONG>(std::min<size_t>(sizes.cbMaximumMessage, bytes.size()));
        std::vector<char> frame(sizes.cbHeader + size + sizes.cbTrailer);
        char* payload = frame.data() + sizes.cbHeader;
        memcpy(payload, bytes.data(), size);
        SecBuffer buffers[] = {
            { sizes.cbHeader, SECBUFFER_STREAM_HEADER, frame.data() },
            { size, SECBUFFER_DATA, payload },
            { sizes.cbTrailer, SECBUFFER_STREAM_TRAILER, payload + size },
            { 0, SECBUFFER_EMPTY, nullptr }
        };
        SecBufferDesc message = { SECBUFFER_VERSION, ARRAYSIZE(buffers), buffers };
        SECURITY_STATUS status = EncryptMessage(&context, 0, &message, 0);
        if (status != SEC_E_OK) {
            SecureZeroMemory(frame.data(), frame.size());
            return status;
        }
        size_t length = buffers[0].cbBuffer + buffers[1].cbBuffer + buffers[2].cbBuffer;
        std::string_view packet(frame.data(), length);
        HRESULT result = NativeSocket::SendAll(connection, packet, canceled);
        if (FAILED(result)) {
            return result;
        }
        bytes.remove_prefix(size);
    }
    return S_OK;
}

/// Delivers bytes buffered by the line reader before reading more from the connection.
HRESULT FtpChannel::Receive(char* buffer, int capacity, int& count) {
    if (cursor < pending.size()) {
        size_t bytes = std::min<size_t>(capacity, pending.size() - cursor);
        memcpy(buffer, pending.data() + cursor, bytes);
        cursor += bytes;
        count = static_cast<int>(bytes);
        return S_OK;
    }
    return ReceiveData(buffer, capacity, count);
}

/// Reads plain socket data or decrypts a TLS record into the caller's buffer.
HRESULT FtpChannel::ReceiveData(char* buffer, int capacity, int& count) {
    if (!sharedCredentials) {
        return ReadSocket(buffer, capacity, count);
    }
    count = 0;
    bool incomplete = false;
    while (!canceled) {
        if (!used || incomplete) {
            HRESULT result = ReadEncrypted();
            if (FAILED(result)) {
                return result;
            }
        }
        SecBuffer buffers[4] = {};
        buffers[0] = SecBuffer{ used, SECBUFFER_DATA, encrypted.data() };
        SecBufferDesc message = { SECBUFFER_VERSION, ARRAYSIZE(buffers), buffers };
        SECURITY_STATUS status = DecryptMessage(&context, &message, 0, nullptr);
        if (status == SEC_I_CONTEXT_EXPIRED) {
            return S_OK;
        }
        incomplete = status == SEC_E_INCOMPLETE_MESSAGE;
        if (incomplete) {
            continue;
        }
        if (status != SEC_E_OK && status != SEC_I_RENEGOTIATE) {
            if (FAILED(status)) {
                return status;
            }
            return SEC_E_INVALID_TOKEN;
        }
        SecBuffer extra = {};
        for (const SecBuffer& part : buffers) {
            if (part.BufferType == SECBUFFER_DATA && part.cbBuffer) {
                if (part.cbBuffer > static_cast<ULONG>(capacity - count)) {
                    return SEC_E_BUFFER_TOO_SMALL;
                }
                memcpy(buffer + count, part.pvBuffer, part.cbBuffer);
                count += part.cbBuffer;
            } else if (part.BufferType == SECBUFFER_EXTRA) {
                extra = part;
            }
        }
        KeepExtra(extra);
        if (status == SEC_I_RENEGOTIATE) {
            HRESULT result = Handshake(false);
            if (FAILED(result)) {
                return result;
            }
        }
        if (count) {
            return S_OK;
        }
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Retains incoming mail and news replies only after authentication has completed.
void FtpChannel::CaptureSource(GopherClient& transfer) {
    source = &transfer;
}

/// Buffers a complete TLS record so a short read leaves the next response intact.
HRESULT FtpChannel::ReadPending() {
    if (cursor < pending.size()) {
        return S_OK;
    }
    pending.resize(32768);
    cursor = 0;
    int count = 0;
    HRESULT result = ReceiveData(pending.data(), static_cast<int>(pending.size()), count);
    if (FAILED(result)) {
        pending.clear();
        return result;
    }
    pending.resize(count);
    if (source) {
        source->AppendSource(pending);
    }
    if (!count) {
        return HRESULT_FROM_WIN32(ERROR_HANDLE_EOF);
    }
    return S_OK;
}

/// Reads a fixed-length literal without consuming any following protocol data.
HRESULT FtpChannel::ReadBytes(std::string& data, size_t length) {
    data.clear();
    while (data.size() < length) {
        if (canceled) {
            return HRESULT_FROM_WIN32(ERROR_CANCELLED);
        }
        HRESULT result = ReadPending();
        if (FAILED(result)) {
            return result;
        }
        size_t bytes = std::min(length - data.size(), pending.size() - cursor);
        data.append(pending, cursor, bytes);
        cursor += bytes;
    }
    return S_OK;
}

/// Reads one bounded line and keeps any bytes following its terminator for the next read.
HRESULT FtpChannel::ReadLine(std::string& line, size_t limit, std::string* original) {
    line.clear();
    while (!canceled) {
        HRESULT result = ReadPending();
        if (FAILED(result)) {
            return result;
        }
        size_t end = pending.find('\n', cursor);
        size_t bytes = std::min(end, pending.size()) - cursor;
        if (line.size() + bytes > limit) {
            return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
        }
        line.append(pending, cursor, bytes);
        cursor += bytes;
        if (end != pending.npos) {
            ++cursor;
            if (original) {
                *original = line + '\n';
            }
            if (line.ends_with('\r')) {
                line.pop_back();
            }
            if (line.find('\0') != line.npos || line.find('\r') != line.npos) {
                return HRESULT_FROM_WIN32(ERROR_BAD_NET_RESP);
            }
            return S_OK;
        }
    }
    return HRESULT_FROM_WIN32(ERROR_CANCELLED);
}

/// Starts a Gemini TLS session using the supplied server key record.
HRESULT FtpChannel::SecureGemini(const std::wstring& host, std::wstring& key) {
    geminiKey = &key;
    return Secure(host);
}

/// Checks the Gemini certificate and compares its key fingerprint with the recorded value.
HRESULT FtpChannel::VerifyGeminiKey() {
    PCCERT_CONTEXT cert = nullptr;
    HRESULT result = QueryContextAttributesW(&context, SECPKG_ATTR_REMOTE_CERT_CONTEXT, &cert);
    if (FAILED(result)) {
        return result;
    }
    std::unique_ptr<const CERT_CONTEXT, decltype(&CertFreeCertificateContext)> leaf(cert,
        CertFreeCertificateContext);
    CERT_CHAIN_PARA parameters = {};
    parameters.cbSize = sizeof(parameters);
    char usage[] = szOID_PKIX_KP_SERVER_AUTH;
    char* usages[] = { usage };
    parameters.RequestedUsage.Usage = CERT_ENHKEY_USAGE{ 1, usages };
    PCCERT_CHAIN_CONTEXT chain = nullptr;
    DWORD flags = CERT_CHAIN_DISABLE_AIA | CERT_CHAIN_CACHE_ONLY_URL_RETRIEVAL;
    if (!CertGetCertificateChain(nullptr, cert, nullptr, cert->hCertStore, &parameters, flags, nullptr,
            &chain)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    SSL_EXTRA_CERT_CHAIN_POLICY_PARA ssl = {};
    ssl.cbSize = sizeof(ssl);
    ssl.dwAuthType = AUTHTYPE_SERVER;
    ssl.pwszServerName = server.data();
    CERT_CHAIN_POLICY_PARA policy = {};
    policy.cbSize = sizeof(policy);
    policy.pvExtraPolicyPara = &ssl;
    if (chain->cChain == 1
            && chain->rgpChain[0]->cElement == 1
            && chain->rgpChain[0]->rgpElement[0]->TrustStatus.dwInfoStatus & CERT_TRUST_IS_SELF_SIGNED) {
        policy.dwFlags = CERT_CHAIN_POLICY_ALLOW_UNKNOWN_CA_FLAG;
    }
    CERT_CHAIN_POLICY_STATUS status = {};
    status.cbSize = sizeof(status);
    BOOL verified = CertVerifyCertificateChainPolicy(CERT_CHAIN_POLICY_SSL, chain, &policy, &status);
    result = verified ? static_cast<HRESULT>(status.dwError) : HRESULT_FROM_WIN32(GetLastError());
    CertFreeCertificateChain(chain);
    if (FAILED(result)) {
        return result;
    }
    BYTE digest[32] = {};
    DWORD bytes = sizeof(digest);
    if (!CryptHashPublicKeyInfo(0, CALG_SHA_256, 0, X509_ASN_ENCODING, &cert->pCertInfo->SubjectPublicKeyInfo,
            digest, &bytes)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    wchar_t text[48] = {};
    DWORD size = ARRAYSIZE(text);
    DWORD format = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
    if (!CryptBinaryToStringW(digest, bytes, format, text, &size)) {
        return HRESULT_FROM_WIN32(GetLastError());
    }
    std::wstring fingerprint(text);
    while (fingerprint.ends_with(L'=')) {
        fingerprint.pop_back();
    }
    if (geminiKey->empty()) {
        *geminiKey = fingerprint;
        return HRESULT_FROM_WIN32(ERROR_LOGON_FAILURE);
    }
    if (*geminiKey != fingerprint) {
        return TRUST_E_SUBJECT_NOT_TRUSTED;
    }
    return S_OK;
}
