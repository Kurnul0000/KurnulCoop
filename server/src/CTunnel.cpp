#include "stdafx.h"
#include "CTunnel.h"
#include "CAccessControl.h"

#include <atomic>
#include <cstring>
#include <mutex>
#include <thread>
#include <functional>
#include <ctime>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
typedef SOCKET socket_t;
typedef int socklen_t;
#define CLOSESOCKET closesocket
static bool IsValidSocket(socket_t s) { return s != INVALID_SOCKET; }
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif
typedef int socket_t;
#define INVALID_SOCKET (-1)
#define CLOSESOCKET close
static bool IsValidSocket(socket_t s) { return s >= 0; }
#endif

namespace
{
// ---------------------------------------------------------------------------------------------
// tiny SHA-1 + base64, only for the WebSocket handshake
// ---------------------------------------------------------------------------------------------
struct Sha1
{
    uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};

    static uint32_t Rol(uint32_t v, int b) { return (v << b) | (v >> (32 - b)); }

    void Block(const uint8_t* p)
    {
        uint32_t w[80];
        for (int i = 0; i < 16; i++)
            w[i] = (uint32_t)p[i * 4] << 24 | (uint32_t)p[i * 4 + 1] << 16 | (uint32_t)p[i * 4 + 2] << 8 | p[i * 4 + 3];
        for (int i = 16; i < 80; i++)
            w[i] = Rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
        for (int i = 0; i < 80; i++)
        {
            uint32_t f, k;
            if (i < 20) { f = (b & c) | (~b & d); k = 0x5A827999; }
            else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1; }
            else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
            else { f = b ^ c ^ d; k = 0xCA62C1D6; }
            uint32_t t = Rol(a, 5) + f + e + k + w[i];
            e = d; d = c; c = Rol(b, 30); b = a; a = t;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
    }

    std::string Digest(const std::string& msg)
    {
        std::string data = msg;
        uint64_t bitLen = (uint64_t)msg.size() * 8;
        data += (char)0x80;
        while (data.size() % 64 != 56)
            data += (char)0;
        for (int i = 7; i >= 0; i--)
            data += (char)((bitLen >> (i * 8)) & 0xFF);
        for (size_t i = 0; i < data.size(); i += 64)
            Block((const uint8_t*)data.data() + i);

        std::string out;
        for (uint32_t v : h)
            for (int i = 3; i >= 0; i--)
                out += (char)((v >> (i * 8)) & 0xFF);
        return out;
    }
};

std::string Base64(const std::string& in)
{
    static const char* t = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    size_t i = 0;
    for (; i + 2 < in.size(); i += 3)
    {
        uint32_t n = (uint8_t)in[i] << 16 | (uint8_t)in[i + 1] << 8 | (uint8_t)in[i + 2];
        out += t[n >> 18]; out += t[(n >> 12) & 63]; out += t[(n >> 6) & 63]; out += t[n & 63];
    }
    if (i + 1 == in.size())
    {
        uint32_t n = (uint8_t)in[i] << 16;
        out += t[n >> 18]; out += t[(n >> 12) & 63]; out += "==";
    }
    else if (i + 2 == in.size())
    {
        uint32_t n = (uint8_t)in[i] << 16 | (uint8_t)in[i + 1] << 8;
        out += t[n >> 18]; out += t[(n >> 12) & 63]; out += t[(n >> 6) & 63]; out += '=';
    }
    return out;
}

std::string Lower(std::string s)
{
    for (char& c : s)
        c = (char)tolower((unsigned char)c);
    return s;
}

bool SendAll(socket_t s, const char* data, size_t len)
{
    while (len > 0)
    {
        int n = send(s, data, (int)len, 0);
        if (n <= 0)
            return false;
        data += n;
        len -= (size_t)n;
    }
    return true;
}

// ---------------------------------------------------------------------------------------------
// one tunnelled player: WebSocket <-> UDP
// ---------------------------------------------------------------------------------------------
constexpr size_t MAX_MESSAGE = 64 * 1024;
std::atomic<int> g_activeConnections{0};
std::atomic<bool> g_running{false};
uint16_t g_gamePort = 0;

void SendWebSocketFrame(socket_t s, uint8_t opcode, const char* payload, size_t len)
{
    std::string frame;
    frame += (char)(0x80 | opcode);
    if (len < 126)
    {
        frame += (char)len;
    }
    else if (len <= 0xFFFF)
    {
        frame += (char)126;
        frame += (char)((len >> 8) & 0xFF);
        frame += (char)(len & 0xFF);
    }
    else
    {
        frame += (char)127;
        for (int i = 7; i >= 0; i--)
            frame += (char)(((uint64_t)len >> (i * 8)) & 0xFF);
    }
    frame.append(payload, len);
    SendAll(s, frame.data(), frame.size());
}

const char* kInfoPage =
    "HTTP/1.1 200 OK\r\n"
    "Content-Type: text/html; charset=utf-8\r\n"
    "Connection: close\r\n\r\n"
    "<!doctype html><meta charset=utf-8><title>CoopAndreas server</title>"
    "<body style=\"font-family:sans-serif;max-width:40em;margin:4em auto;line-height:1.5\">"
    "<h1>This is a CoopAndreas server link</h1>"
    "<p>There's nothing to see in the browser. Copy this page's address, open <b>LaunchCoopAndreas</b>, "
    "paste it into <i>Server</i>, add the room password the host gave you and press <b>Play</b>.</p></body>";

void HandleConnection(socket_t client)
{
    g_activeConnections++;

    // ---- HTTP upgrade request
    std::string request;
    char buf[4096];
    while (request.find("\r\n\r\n") == std::string::npos && request.size() < 16384)
    {
        int n = recv(client, buf, sizeof(buf), 0);
        if (n <= 0)
            break;
        request.append(buf, (size_t)n);
    }

    std::string lowerReq = Lower(request);
    size_t keyPos = lowerReq.find("sec-websocket-key:");
    bool isUpgrade = lowerReq.find("upgrade: websocket") != std::string::npos && keyPos != std::string::npos;

    if (!isUpgrade)
    {
        SendAll(client, kInfoPage, strlen(kInfoPage));
        CLOSESOCKET(client);
        g_activeConnections--;
        return;
    }

    size_t valueStart = keyPos + strlen("sec-websocket-key:");
    size_t lineEnd = request.find("\r\n", valueStart);
    std::string key = request.substr(valueStart, lineEnd - valueStart);
    key.erase(0, key.find_first_not_of(" \t"));
    key.erase(key.find_last_not_of(" \t") + 1);

    std::string accept = Base64(Sha1().Digest(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"));
    std::string response =
        "HTTP/1.1 101 Switching Protocols\r\n"
        "Upgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Accept: " + accept + "\r\n\r\n";
    if (!SendAll(client, response.data(), response.size()))
    {
        CLOSESOCKET(client);
        g_activeConnections--;
        return;
    }

    // anything after the headers already belongs to the WebSocket stream
    std::string stream = request.substr(request.find("\r\n\r\n") + 4);

    // ---- our own UDP socket towards the real game server
    socket_t udp = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);

    // send from 127.0.0.2 so the server can tell tunnelled players apart from the host's own game
    // on 127.0.0.1 (the whole 127/8 range is loopback on Linux and Windows)
    sockaddr_in from{};
    from.sin_family = AF_INET;
    from.sin_addr.s_addr = htonl(0x7F000002);
    from.sin_port = 0;
    bind(udp, (sockaddr*)&from, sizeof(from));

    sockaddr_in server{};
    server.sin_family = AF_INET;
    server.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    server.sin_port = htons(g_gamePort);
    connect(udp, (sockaddr*)&server, sizeof(server));

    int flag = 1;
    setsockopt(client, IPPROTO_TCP, TCP_NODELAY, (const char*)&flag, sizeof(flag));

    std::string fragmented;
    time_t lastActivity = time(nullptr);
    bool open = true;

    while (open && g_running)
    {
        fd_set set;
        FD_ZERO(&set);
        FD_SET(client, &set);
        FD_SET(udp, &set);
        timeval tv{1, 0};
        int maxFd = (int)(client > udp ? client : udp);
        int ready = select(maxFd + 1, &set, nullptr, nullptr, &tv);

        if (ready <= 0)
        {
            // the game pings constantly, so a long silence means the player is gone
            if (time(nullptr) - lastActivity > 90)
                break;
            continue;
        }
        lastActivity = time(nullptr);

        if (FD_ISSET(udp, &set))
        {
            int n = recv(udp, buf, sizeof(buf), 0);
            if (n > 0)
                SendWebSocketFrame(client, 0x2, buf, (size_t)n);
        }

        if (FD_ISSET(client, &set))
        {
            int n = recv(client, buf, sizeof(buf), 0);
            if (n <= 0)
                break;
            stream.append(buf, (size_t)n);

            // parse as many complete frames as we have
            while (true)
            {
                if (stream.size() < 2)
                    break;
                const uint8_t* p = (const uint8_t*)stream.data();
                bool fin = p[0] & 0x80;
                uint8_t opcode = p[0] & 0x0F;
                bool masked = p[1] & 0x80;
                uint64_t len = p[1] & 0x7F;
                size_t header = 2;
                if (len == 126)
                {
                    if (stream.size() < 4)
                        break;
                    len = (uint64_t)p[2] << 8 | p[3];
                    header = 4;
                }
                else if (len == 127)
                {
                    if (stream.size() < 10)
                        break;
                    len = 0;
                    for (int i = 0; i < 8; i++)
                        len = len << 8 | p[2 + i];
                    header = 10;
                }
                if (len > MAX_MESSAGE)
                {
                    open = false;
                    break;
                }
                size_t total = header + (masked ? 4 : 0) + (size_t)len;
                if (stream.size() < total)
                    break;

                std::string payload = stream.substr(header + (masked ? 4 : 0), (size_t)len);
                if (masked)
                {
                    const uint8_t* mask = p + header;
                    for (size_t i = 0; i < payload.size(); i++)
                        payload[i] ^= mask[i % 4];
                }
                stream.erase(0, total);

                if (opcode == 0x8)  // close
                {
                    SendWebSocketFrame(client, 0x8, nullptr, 0);
                    open = false;
                    break;
                }
                if (opcode == 0x9)  // ping
                {
                    SendWebSocketFrame(client, 0xA, payload.data(), payload.size());
                    continue;
                }
                if (opcode == 0xA)  // pong
                    continue;

                if (opcode == 0x2 || opcode == 0x1 || opcode == 0x0)
                {
                    fragmented += payload;
                    if (fragmented.size() > MAX_MESSAGE)
                    {
                        open = false;
                        break;
                    }
                    if (fin)
                    {
                        send(udp, fragmented.data(), (int)fragmented.size(), 0);
                        fragmented.clear();
                    }
                }
            }
        }
    }

    CLOSESOCKET(udp);
    CLOSESOCKET(client);
    g_activeConnections--;
}

socket_t g_listen = INVALID_SOCKET;
std::thread g_acceptThread;

void AcceptLoop()
{
    while (g_running)
    {
        fd_set set;
        FD_ZERO(&set);
        FD_SET(g_listen, &set);
        timeval tv{0, 500000};
        if (select((int)g_listen + 1, &set, nullptr, nullptr, &tv) <= 0)
            continue;

        socket_t client = accept(g_listen, nullptr, nullptr);
        if (!IsValidSocket(client))
            continue;

        if (g_activeConnections >= 64)
        {
            CLOSESOCKET(client);
            continue;
        }
        std::thread(HandleConnection, client).detach();
    }
}

// ---------------------------------------------------------------------------------------------
// cloudflared child process
// ---------------------------------------------------------------------------------------------
std::mutex g_linkMutex;
std::string g_publicLink;
std::atomic<bool> g_linkAnnounced{false};
std::atomic<bool> g_cloudflaredExited{false};
std::thread g_cloudflaredThread;

#ifdef _WIN32
HANDLE g_job = nullptr;
HANDLE g_process = nullptr;
#else
pid_t g_pid = -1;
#endif

void ParseCloudflaredLine(const std::string& line)
{
    size_t start = line.find("https://");
    if (start == std::string::npos)
        return;
    size_t end = line.find_first_of(" \t|\r\n", start);
    std::string url = line.substr(start, end == std::string::npos ? std::string::npos : end - start);
    if (url.find(".trycloudflare.com") == std::string::npos)
        return;

    std::lock_guard<std::mutex> lock(g_linkMutex);
    if (g_publicLink.empty())
        g_publicLink = url;
}

void ReadCloudflaredOutput(std::function<int(char*, int)> readFn)
{
    std::string pending;
    std::string tail;  // last lines, to explain a failure
    char buf[1024];
    while (true)
    {
        int n = readFn(buf, sizeof(buf));
        if (n <= 0)
            break;
        pending.append(buf, (size_t)n);
        size_t nl;
        while ((nl = pending.find('\n')) != std::string::npos)
        {
            std::string line = pending.substr(0, nl);
            pending.erase(0, nl + 1);
            ParseCloudflaredLine(line);
            tail += line + "\n";
            if (tail.size() > 2000)
                tail.erase(0, tail.size() - 2000);
        }
    }
    g_cloudflaredExited = true;

    if (g_running)
    {
        std::lock_guard<std::mutex> lock(g_linkMutex);
        logger::error("cloudflared stopped%s. Its last output was:\n%s", g_publicLink.empty() ? " before giving us a link" : "",
            tail.c_str());
    }
}

std::string FindCloudflared(const std::string& configured)
{
    if (!configured.empty())
        return configured;
    if (const char* env = getenv("CLOUDFLARED"))
        return env;

#ifdef _WIN32
    const char* exeName = "cloudflared.exe";
#else
    const char* exeName = "cloudflared";
#endif
    std::error_code ec;
    if (std::filesystem::exists(std::filesystem::current_path() / exeName, ec))
        return (std::filesystem::current_path() / exeName).string();
    return exeName;  // let the OS search PATH
}

bool LaunchCloudflared(const std::string& exe, uint16_t bridgePort)
{
    std::string url = "http://127.0.0.1:" + std::to_string(bridgePort);

#ifdef _WIN32
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE readPipe, writePipe;
    if (!CreatePipe(&readPipe, &writePipe, &sa, 0))
        return false;
    SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOA si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = writePipe;
    si.hStdError = writePipe;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

    std::string cmd = "\"" + exe + "\" tunnel --no-autoupdate --url " + url;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessA(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
    {
        CloseHandle(readPipe);
        CloseHandle(writePipe);
        return false;
    }
    CloseHandle(writePipe);

    // closing the server (even by clicking X) takes cloudflared down with it
    g_job = CreateJobObjectA(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
    info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(g_job, JobObjectExtendedLimitInformation, &info, sizeof(info));
    AssignProcessToJobObject(g_job, pi.hProcess);

    g_process = pi.hProcess;
    CloseHandle(pi.hThread);

    g_cloudflaredThread = std::thread(
        [readPipe]()
        {
            ReadCloudflaredOutput(
                [readPipe](char* b, int size)
                {
                    DWORD read = 0;
                    return ReadFile(readPipe, b, (DWORD)size, &read, nullptr) ? (int)read : -1;
                });
            CloseHandle(readPipe);
        });
    return true;
#else
    int fds[2];
    if (pipe(fds) != 0)
        return false;

    pid_t pid = fork();
    if (pid < 0)
        return false;

    if (pid == 0)
    {
#ifdef __linux__
        prctl(PR_SET_PDEATHSIG, SIGTERM);  // die together with the server
#endif
        dup2(fds[1], STDOUT_FILENO);
        dup2(fds[1], STDERR_FILENO);
        close(fds[0]);
        close(fds[1]);
        execlp(exe.c_str(), exe.c_str(), "tunnel", "--no-autoupdate", "--url", url.c_str(), (char*)nullptr);
        dprintf(STDERR_FILENO, "could not start %s\n", exe.c_str());
        _exit(127);
    }

    close(fds[1]);
    g_pid = pid;
    int readFd = fds[0];
    g_cloudflaredThread = std::thread(
        [readFd]()
        {
            ReadCloudflaredOutput([readFd](char* b, int size) { return (int)read(readFd, b, (size_t)size); });
            close(readFd);
        });
    return true;
#endif
}
}  // namespace

bool CTunnel::Start(uint16_t gamePort, uint16_t bridgePort, const std::string& cloudflaredPath, bool bridgeOnly)
{
#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
#else
    signal(SIGPIPE, SIG_IGN);  // a player dropping mid-send must not kill the server
#endif

    g_gamePort = gamePort;
    g_listen = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    int reuse = 1;
    setsockopt(g_listen, SOL_SOCKET, SO_REUSEADDR, (const char*)&reuse, sizeof(reuse));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);  // only cloudflared needs to reach it
    addr.sin_port = htons(bridgePort);
    if (bind(g_listen, (sockaddr*)&addr, sizeof(addr)) != 0 || listen(g_listen, 16) != 0)
    {
        logger::error("Tunnel: could not listen on 127.0.0.1:%d (is something else using it? change tunnel_port)",
            bridgePort);
        CLOSESOCKET(g_listen);
        return false;
    }

    g_running = true;
    g_acceptThread = std::thread(AcceptLoop);
    ms_bActive = true;

    printf("[Tunnel] : WebSocket bridge on 127.0.0.1:%d -> game port %d\n", bridgePort, gamePort);

    if (bridgeOnly)
        return true;

    std::string exe = FindCloudflared(cloudflaredPath);
    printf("[Tunnel] : Starting Cloudflare quick tunnel (%s)...\n", exe.c_str());
    if (!LaunchCloudflared(exe, bridgePort))
    {
        logger::error("Tunnel: couldn't start cloudflared. Download it from "
                      "https://github.com/cloudflare/cloudflared/releases and put it next to the server, "
                      "or set `cloudflared = <path>` in server-config.ini.");
        return true;  // direct connections still work
    }
    return true;
}

void CTunnel::Stop()
{
    if (!g_running.exchange(false))
        return;
#ifdef _WIN32
    if (g_process)
        TerminateProcess(g_process, 0);
    if (g_job)
        CloseHandle(g_job);
#else
    if (g_pid > 0)
    {
        kill(g_pid, SIGTERM);
        waitpid(g_pid, nullptr, 0);
    }
#endif
    if (g_acceptThread.joinable())
        g_acceptThread.join();
    if (g_cloudflaredThread.joinable())
        g_cloudflaredThread.join();
    CLOSESOCKET(g_listen);
    ms_bActive = false;
}

std::string CTunnel::GetPublicLink()
{
    std::lock_guard<std::mutex> lock(g_linkMutex);
    return g_publicLink;
}

void CTunnel::Update()
{
    if (g_linkAnnounced)
        return;

    std::string link = GetPublicLink();
    if (link.empty())
        return;

    g_linkAnnounced = true;
    printf("\n");
    printf("  ==============================================================\n");
    printf("   Your server is online. Send these two things to your friends:\n");
    printf("\n");
    printf("     Link:      %s\n", link.c_str());
    if (CAccessControl::HasPassword())
        printf("     Password:  %s\n", CAccessControl::GetPassword().c_str());
    else
        printf("     Password:  (none - anyone with the link can join)\n");
    printf("\n");
    printf("   They paste them into LaunchCoopAndreas and press Play.\n");
    printf("   The link changes every time the server starts.\n");
    printf("   Type `help` here for host commands (list, kick, ban...).\n");
    printf("  ==============================================================\n\n");
    fflush(stdout);
}
