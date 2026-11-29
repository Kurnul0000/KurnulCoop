#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>

#include <atomic>
#include <cctype>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "CTunnelClient.h"

namespace
{
struct ParsedLink
{
    std::wstring host;
    std::wstring path = L"/";
    INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
    bool secure = true;
};

std::wstring Widen(const std::string& s)
{
    return std::wstring(s.begin(), s.end());  // links are plain ASCII
}

std::string Trim(const std::string& s)
{
    size_t b = 0, e = s.size();
    while (b < e && isspace((unsigned char)s[b]))
        b++;
    while (e > b && isspace((unsigned char)s[e - 1]))
        e--;
    return s.substr(b, e - b);
}

bool ParseLink(const std::string& rawLink, ParsedLink& out, std::string& error)
{
    std::string link = Trim(rawLink);
    std::string lower = link;
    for (char& c : lower)
        c = (char)tolower((unsigned char)c);

    size_t rest = 0;
    if (lower.rfind("https://", 0) == 0 || lower.rfind("wss://", 0) == 0)
    {
        out.secure = true;
        rest = link.find("://") + 3;
    }
    else if (lower.rfind("http://", 0) == 0 || lower.rfind("ws://", 0) == 0)
    {
        out.secure = false;
        rest = link.find("://") + 3;
    }
    else
    {
        out.secure = true;  // a bare "xxx.trycloudflare.com"
    }
    out.port = out.secure ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT;

    std::string hostPort = link.substr(rest);
    size_t slash = hostPort.find('/');
    if (slash != std::string::npos)
    {
        out.path = Widen(hostPort.substr(slash));
        hostPort = hostPort.substr(0, slash);
    }

    size_t colon = hostPort.rfind(':');
    if (colon != std::string::npos)
    {
        int port = atoi(hostPort.c_str() + colon + 1);
        if (port <= 0 || port > 65535)
        {
            error = "the port in the link is not valid";
            return false;
        }
        out.port = (INTERNET_PORT)port;
        hostPort = hostPort.substr(0, colon);
    }

    if (hostPort.empty())
    {
        error = "the link has no host name";
        return false;
    }
    out.host = Widen(hostPort);
    return true;
}

class Relay
{
public:
    bool Start(const std::string& link, uint16_t& outPort, std::string& error)
    {
        if (!ParseLink(link, m_link, error))
            return false;

        WSADATA wsa;
        WSAStartup(MAKEWORD(2, 2), &wsa);

        m_udp = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (m_udp == INVALID_SOCKET)
        {
            error = "could not create a local UDP socket";
            return false;
        }

        sockaddr_in local{};
        local.sin_family = AF_INET;
        local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        local.sin_port = 0;
        if (bind(m_udp, (sockaddr*)&local, sizeof(local)) != 0)
        {
            error = "could not bind a local UDP socket";
            closesocket(m_udp);
            m_udp = INVALID_SOCKET;
            return false;
        }

        int len = sizeof(local);
        getsockname(m_udp, (sockaddr*)&local, &len);
        outPort = ntohs(local.sin_port);

        m_running = true;
        m_udpDone = m_wsDone = false;
        m_udpThread = std::thread([this] { UdpLoop(); m_udpDone = true; });
        m_wsThread = std::thread([this] { WebSocketLoop(); m_wsDone = true; });
        return true;
    }

    // returns false if a worker thread didn't finish in time; the Relay must then be leaked,
    // not deleted, since that thread still uses it
    bool Stop()
    {
        if (!m_running.exchange(false))
            return true;

        CloseWebSocket();
        if (m_udp != INVALID_SOCKET)
        {
            closesocket(m_udp);
            m_udp = INVALID_SOCKET;
        }

        // never hang the game on exit because of a stuck network call
        DWORD start = GetTickCount();
        while ((!m_udpDone || !m_wsDone) && GetTickCount() - start < 2000)
            Sleep(10);

        bool clean = m_udpDone && m_wsDone;
        if (clean)
        {
            m_udpThread.join();
            m_wsThread.join();
        }
        else
        {
            m_udpThread.detach();
            m_wsThread.detach();
        }
        return clean;
    }

    bool IsRunning() const { return m_running; }

    bool Connect(std::string& error)
    {
        std::lock_guard<std::mutex> lock(m_connectMutex);
        if (m_ws)
            return true;

        HINTERNET session = WinHttpOpen(
            L"CoopAndreas", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!session)
        {
            error = "WinHttpOpen failed (" + std::to_string(GetLastError()) + ")";
            return false;
        }

        DWORD timeout = 10000;
        WinHttpSetTimeouts(session, timeout, timeout, timeout, timeout);

        HINTERNET connect = WinHttpConnect(session, m_link.host.c_str(), m_link.port, 0);
        HINTERNET request = connect ? WinHttpOpenRequest(connect, L"GET", m_link.path.c_str(), nullptr,
                                          WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                          m_link.secure ? WINHTTP_FLAG_SECURE : 0)
                                    : nullptr;

        bool ok = request && WinHttpSetOption(request, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0) &&
                  WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, nullptr, 0, 0, 0) &&
                  WinHttpReceiveResponse(request, nullptr);

        if (!ok)
        {
            error = "could not reach the server link (" + std::to_string(GetLastError()) + ")";
        }
        else
        {
            DWORD status = 0, size = sizeof(status);
            WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX);
            if (status != 101)
            {
                ok = false;
                error = status == 530 || status == 404 || status == 502
                            ? "the tunnel link is not active anymore, ask the host for the new one"
                            : "the link answered with HTTP " + std::to_string(status) + " instead of a WebSocket";
            }
        }

        HINTERNET ws = ok ? WinHttpWebSocketCompleteUpgrade(request, 0) : nullptr;
        if (ok && !ws)
            error = "WebSocket upgrade failed (" + std::to_string(GetLastError()) + ")";

        if (request)
            WinHttpCloseHandle(request);

        if (!ws)
        {
            if (connect)
                WinHttpCloseHandle(connect);
            WinHttpCloseHandle(session);
            return false;
        }

        m_session = session;
        m_connect = connect;
        m_ws = ws;
        return true;
    }

private:
    void CloseWebSocket()
    {
        std::lock_guard<std::mutex> lock(m_connectMutex);
        // No WinHttpWebSocketClose here: it waits for the other side's close frame and deadlocks
        // against a receive that's still pending on the other thread (seen under Wine). Closing the
        // handle cancels that receive instead.
        if (HINTERNET ws = m_ws.exchange(nullptr))
        {
            WinHttpCloseHandle(ws);
        }
        if (m_connect)
        {
            WinHttpCloseHandle(m_connect);
            m_connect = nullptr;
        }
        if (m_session)
        {
            WinHttpCloseHandle(m_session);
            m_session = nullptr;
        }
    }

    // game -> server
    void UdpLoop()
    {
        std::vector<char> buffer(65536);
        DWORD lastFailedConnect = 0;

        while (m_running)
        {
            fd_set set;
            FD_ZERO(&set);
            FD_SET(m_udp, &set);
            timeval tv{0, 250000};
            if (select(0, &set, nullptr, nullptr, &tv) <= 0)
                continue;

            sockaddr_in from{};
            int fromLen = sizeof(from);
            int n = recvfrom(m_udp, buffer.data(), (int)buffer.size(), 0, (sockaddr*)&from, &fromLen);
            if (n <= 0)
                continue;

            {
                std::lock_guard<std::mutex> lock(m_gameAddrMutex);
                m_gameAddr = from;
                m_hasGameAddr = true;
            }

            if (!m_ws)
            {
                // ENet retries on its own, so don't hammer a dead link
                if (lastFailedConnect && GetTickCount() - lastFailedConnect < 3000)
                    continue;

                std::string error;
                if (!Connect(error))
                {
                    lastFailedConnect = GetTickCount();
                    OutputDebugStringA(("[tunnel] " + error + "\n").c_str());
                    continue;
                }
                lastFailedConnect = 0;
            }

            HINTERNET ws = m_ws;
            if (ws && WinHttpWebSocketSend(ws, WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE, buffer.data(), n) !=
                          NO_ERROR)
            {
                CloseWebSocket();
            }
        }
    }

    // server -> game
    void WebSocketLoop()
    {
        std::vector<char> buffer(65536);
        std::vector<char> message;

        while (m_running)
        {
            HINTERNET ws = m_ws;
            if (!ws)
            {
                Sleep(20);
                continue;
            }

            DWORD read = 0;
            WINHTTP_WEB_SOCKET_BUFFER_TYPE type;
            DWORD result = WinHttpWebSocketReceive(ws, buffer.data(), (DWORD)buffer.size(), &read, &type);
            if (result != NO_ERROR || type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE)
            {
                if (m_running)
                    CloseWebSocket();
                continue;
            }

            message.insert(message.end(), buffer.begin(), buffer.begin() + read);
            if (type == WINHTTP_WEB_SOCKET_BINARY_FRAGMENT_BUFFER_TYPE ||
                type == WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE)
            {
                continue;  // wait for the rest of the message
            }

            if (type == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE && !message.empty())
            {
                sockaddr_in to{};
                bool has;
                {
                    std::lock_guard<std::mutex> lock(m_gameAddrMutex);
                    to = m_gameAddr;
                    has = m_hasGameAddr;
                }
                if (has)
                    sendto(m_udp, message.data(), (int)message.size(), 0, (sockaddr*)&to, sizeof(to));
            }
            message.clear();
        }
    }

    ParsedLink m_link;
    SOCKET m_udp = INVALID_SOCKET;
    std::atomic<bool> m_running{false};
    std::atomic<bool> m_udpDone{true}, m_wsDone{true};
    std::thread m_udpThread, m_wsThread;

    std::mutex m_connectMutex;
    HINTERNET m_session = nullptr, m_connect = nullptr;
    std::atomic<HINTERNET> m_ws{nullptr};

    std::mutex m_gameAddrMutex;
    sockaddr_in m_gameAddr{};
    bool m_hasGameAddr = false;
};

Relay* g_pRelay = nullptr;
}  // namespace

bool CTunnelClient::LooksLikeTunnelLink(const std::string& rawAddress)
{
    std::string a = Trim(rawAddress);
    for (char& c : a)
        c = (char)tolower((unsigned char)c);

    if (a.find("://") != std::string::npos)
        return true;
    if (a.find("trycloudflare.com") != std::string::npos)
        return true;

    // a dotted IPv4 (with or without :port) is a normal direct connection
    for (char c : a)
    {
        if (!isdigit((unsigned char)c) && c != '.' && c != ':')
            return true;  // has letters -> a host name, treat it as a link
    }
    return false;
}

uint16_t CTunnelClient::Start(const std::string& link, std::string& error)
{
    Stop();
    g_pRelay = new Relay();
    uint16_t port = 0;
    if (!g_pRelay->Start(link, port, error))
    {
        delete g_pRelay;
        g_pRelay = nullptr;
        return 0;
    }
    return port;
}

void CTunnelClient::Stop()
{
    if (g_pRelay)
    {
        if (g_pRelay->Stop())
            delete g_pRelay;
        g_pRelay = nullptr;
    }
}

bool CTunnelClient::IsRunning()
{
    return g_pRelay && g_pRelay->IsRunning();
}

bool CTunnelClient::TestConnection(const std::string& link, std::string& error)
{
    if (!g_pRelay)
    {
        if (!Start(link, error))
            return false;
    }
    return g_pRelay->Connect(error);
}
