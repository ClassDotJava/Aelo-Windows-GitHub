/** Talks to the Discord app on this computer, so a profile can say "Playing
 * Aelo Viewer". SPDX-License-Identifier: LGPL-2.1-only
 *
 * Discord listens on a local pipe. Nothing here goes over the network and no
 * Discord account, password or token is involved: it is a short message saying
 * what to show, and Discord drops it by itself when the pipe closes.
 *
 * Everything slow happens on one quiet thread of its own. The viewer only ever
 * hands over words, so neither drawing nor quitting waits for Discord.
 * No viewer headers on purpose: the tests run this file against a pretend Discord. */
#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

namespace AeloDiscord
{
// What a profile shows under the viewer's name.
struct Activity
{
    std::string details, state;
    std::int64_t since = 0; // seconds since 1970; Discord counts up from it
    bool operator==(const Activity& o) const { return details == o.details && state == o.state && since == o.since; }
};

// Discord wants 2 to 128 characters. Cut between letters, never inside one.
inline std::string fitted(std::string text)
{
    const size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    text = text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
    if (text.size() > 120)
    {
        size_t end = 117;
        while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80) --end;
        text = text.substr(0, end) + "...";
    }
    return text.size() < 2 ? text + " " : text;
}
inline std::string quoted(const std::string& text)
{
    static const char* hex = "0123456789abcdef";
    std::string out = "\"";
    for (const char raw : text)
    {
        const auto c = static_cast<unsigned char>(raw);
        if (raw == '"' || raw == '\\') { out += '\\'; out += raw; }
        else if (c < 0x20) { out += "\\u00"; out += hex[c >> 4]; out += hex[c & 15]; }
        else out += raw;
    }
    return out + "\"";
}
inline std::string hello(const std::string& application)
{
    return "{\"v\":1,\"client_id\":" + quoted(application) + "}";
}
// `shown` null takes the card down again.
inline std::string message(const Activity* shown, std::uint32_t process, std::uint64_t number)
{
    std::string json = "{\"cmd\":\"SET_ACTIVITY\",\"args\":{\"pid\":" + std::to_string(process);
    if (shown)
    {
        json += ",\"activity\":{\"type\":0,\"instance\":false";
        if (const auto text = fitted(shown->details); !text.empty()) json += ",\"details\":" + quoted(text);
        if (const auto text = fitted(shown->state); !text.empty()) json += ",\"state\":" + quoted(text);
        if (shown->since > 0) json += ",\"timestamps\":{\"start\":" + std::to_string(shown->since * 1000) + "}";
        json += "}";
    }
    return json + "},\"nonce\":\"" + std::to_string(number) + "\"}";
}

// One connection to Discord. Every call returns within a moment.
class Pipe
{
public:
    enum Code : std::uint32_t { Handshake = 0, Frame = 1, Close = 2, Ping = 3, Pong = 4 };
    ~Pipe() { close(); }
    bool open(const std::string& name)
    {
        close();
        for (int i = 0; i < 10; ++i)
        {
#if defined(_WIN32)
            const std::string path = "\\\\.\\pipe\\" + name + std::to_string(i);
            mPipe = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (mPipe != INVALID_HANDLE_VALUE) return true;
#else
            for (const auto& folder : folders())
            {
                sockaddr_un at{};
                at.sun_family = AF_UNIX;
                const std::string path = folder + name + std::to_string(i);
                if (path.size() >= sizeof(at.sun_path)) continue;
                std::memcpy(at.sun_path, path.c_str(), path.size() + 1);
                const int made = ::socket(AF_UNIX, SOCK_STREAM, 0);
                if (made < 0) return false;
                ::fcntl(made, F_SETFD, FD_CLOEXEC);
#ifdef SO_NOSIGPIPE
                const int on = 1;
                ::setsockopt(made, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif
                if (::connect(made, reinterpret_cast<const sockaddr*>(&at), sizeof(at)) == 0)
                {
                    ::fcntl(made, F_SETFL, ::fcntl(made, F_GETFL, 0) | O_NONBLOCK);
                    mPipe = made;
                    return true;
                }
                ::close(made);
            }
#endif
        }
        return false;
    }
    bool isOpen() const { return mPipe != none(); }
    void close()
    {
        if (isOpen())
#if defined(_WIN32)
            CloseHandle(mPipe);
#else
            ::close(mPipe);
#endif
        mPipe = none();
        mIn.clear();
    }
    bool send(Code code, const std::string& text)
    {
        if (!isOpen()) return false;
        std::string all(8, '\0');
        const auto put = [&](size_t at, std::uint32_t v) { for (int i = 0; i < 4; ++i) all[at + i] = static_cast<char>(v >> (8 * i) & 255); };
        put(0, code);
        put(4, static_cast<std::uint32_t>(text.size()));
        all += text;
#if defined(_WIN32)
        DWORD wrote = 0;
        if (WriteFile(mPipe, all.data(), static_cast<DWORD>(all.size()), &wrote, nullptr) && wrote == all.size()) return true;
#else
        int flags = 0;
#ifdef MSG_NOSIGNAL
        flags = MSG_NOSIGNAL;
#endif
        if (::send(mPipe, all.data(), all.size(), flags) == static_cast<ssize_t>(all.size())) return true;
#endif
        close();
        return false;
    }
    // The next whole message, if one has arrived. Closes when Discord has left.
    bool receive(Code& code, std::string& text)
    {
        fill();
        const auto number = [&](size_t at) { std::uint32_t v = 0; for (int i = 0; i < 4; ++i) v |= std::uint32_t(static_cast<unsigned char>(mIn[at + i])) << (8 * i); return v; };
        if (mIn.size() < 8) return false;
        const std::uint32_t length = number(4);
        if (length > 65536) { close(); return false; } // not Discord
        if (mIn.size() < 8 + size_t(length)) return false;
        code = static_cast<Code>(number(0));
        text = mIn.substr(8, length);
        mIn.erase(0, 8 + size_t(length));
        return true;
    }

private:
    std::string mIn;
#if defined(_WIN32)
    HANDLE mPipe = INVALID_HANDLE_VALUE;
    static HANDLE none() { return INVALID_HANDLE_VALUE; }
#else
    int mPipe = -1;
    static int none() { return -1; }
    static std::vector<std::string> folders()
    {
        std::vector<std::string> all;
        for (const char* name : {"XDG_RUNTIME_DIR", "TMPDIR", "TMP", "TEMP"})
            if (const char* value = std::getenv(name); value && *value)
            {
                std::string base = value;
                if (base.back() != '/') base += '/';
                all.push_back(base);
                all.push_back(base + "app/com.discordapp.Discord/");
                all.push_back(base + "snap.discord/");
            }
        all.push_back("/tmp/");
        return all;
    }
#endif
    void fill()
    {
        char part[4096];
        while (isOpen() && mIn.size() < 131072)
        {
#if defined(_WIN32)
            DWORD waiting = 0, got = 0;
            if (!PeekNamedPipe(mPipe, nullptr, 0, nullptr, &waiting, nullptr)) { const auto kept = mIn; close(); mIn = kept; return; }
            if (!waiting) return;
            if (!ReadFile(mPipe, part, std::min<DWORD>(waiting, sizeof(part)), &got, nullptr) || !got) { close(); return; }
#else
            const ssize_t got = ::recv(mPipe, part, sizeof(part), 0);
            if (got < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) return;
            if (got <= 0) { const auto kept = mIn; close(); mIn = kept; return; }
#endif
            mIn.append(part, static_cast<size_t>(got));
        }
    }
};

struct Pace { int retry = 20000, between = 5000, tick = 400, answer = 4000; }; // milliseconds

// Keeps a card up for as long as it is wanted, and finds Discord again when it
// is started later or restarted.
class Presence
{
public:
    enum class Link { Off, Looking, Shown, Refused };

    Presence(std::string application, std::uint32_t process, std::string pipe = "discord-ipc-", Pace pace = {})
        : mShared(std::make_shared<Shared>())
    {
        mShared->application = std::move(application);
        mShared->process = process;
        mShared->pipe = std::move(pipe);
        mShared->pace = pace;
    }
    ~Presence() { stop(); }
    void show(const Activity& activity)
    {
        {
            std::lock_guard<std::mutex> lock(mShared->lock);
            if (mShared->wanted && mShared->activity == activity) return;
            mShared->wanted = true;
            mShared->activity = activity;
            ++mShared->version;
        }
        if (!mStarted) // the thread holds its own share, so leaving never waits for it
        {
            mStarted = true;
            std::thread([shared = mShared] { run(*shared); }).detach();
        }
        mShared->wake.notify_all();
    }
    void hide()
    {
        {
            std::lock_guard<std::mutex> lock(mShared->lock);
            if (!mShared->wanted) return;
            mShared->wanted = false;
            ++mShared->version;
        }
        mShared->wake.notify_all();
    }
    void stop()
    {
        { std::lock_guard<std::mutex> lock(mShared->lock); mShared->leaving = true; }
        mShared->wake.notify_all();
    }
    Link link() const { std::lock_guard<std::mutex> lock(mShared->lock); return mShared->link; }

private:
    struct Shared
    {
        mutable std::mutex lock;
        std::condition_variable wake;
        std::string application, pipe;
        std::uint32_t process = 0;
        Pace pace;
        Activity activity;
        bool wanted = false, leaving = false;
        std::uint64_t version = 0;
        Link link = Link::Off;
    };
    std::shared_ptr<Shared> mShared;
    bool mStarted = false;

    static void run(Shared& s)
    {
        using Clock = std::chrono::steady_clock;
        const auto ms = [](int n) { return std::chrono::milliseconds(n); };
        Pipe pipe;
        bool ready = false, refused = false;
        std::uint64_t sent = 0, number = 0;
        auto tryAt = Clock::now(), sendAt = tryAt, answerBy = tryAt;
        std::unique_lock<std::mutex> lock(s.lock);
        while (!s.leaving)
        {
            const bool wanted = s.wanted && !refused;
            const Activity activity = s.activity;
            const std::uint64_t version = s.version;
            lock.unlock();

            const auto now = Clock::now();
            if (!wanted && pipe.isOpen()) { if (ready) pipe.send(Pipe::Frame, message(nullptr, s.process, ++number)); pipe.close(); tryAt = now; }
            if (wanted && !pipe.isOpen() && now >= tryAt)
            {
                ready = false;
                tryAt = now + ms(s.pace.retry);
                if (pipe.open(s.pipe) && pipe.send(Pipe::Handshake, hello(s.application))) answerBy = now + ms(s.pace.answer);
            }
            Pipe::Code code;
            std::string text;
            while (pipe.receive(code, text))
            {
                if (code == Pipe::Ping) pipe.send(Pipe::Pong, text);
                else if (code == Pipe::Close)
                {
                    // 4000: Discord does not know this application. Asking again will not help.
                    if (text.find("4000") != std::string::npos) refused = true;
                    pipe.close();
                }
                else if (text.find("\"READY\"") != std::string::npos) { ready = true; sent = 0; sendAt = now; }
            }
            if (!pipe.isOpen()) ready = false;
            else if (!ready && now > answerBy) pipe.close();
            if (ready && sent != version && now >= sendAt && pipe.send(Pipe::Frame, message(&activity, s.process, ++number)))
            {
                sent = version;
                sendAt = now + ms(s.pace.between); // Discord takes about five changes every twenty seconds
            }

            lock.lock();
            s.link = refused ? Link::Refused : !s.wanted ? Link::Off : ready && sent ? Link::Shown : Link::Looking;
            if (s.leaving) break;
            const auto seen = s.version;
            const auto nap = !s.wanted || refused ? ms(60000) : pipe.isOpen() ? ms(s.pace.tick) : std::chrono::duration_cast<std::chrono::milliseconds>(std::max(tryAt - Clock::now(), Clock::duration(ms(50))));
            s.wake.wait_for(lock, nap, [&] { return s.leaving || s.version != seen || (s.version != version && !pipe.isOpen()); });
        }
        lock.unlock();
        pipe.close(); // Discord takes the card down by itself
    }
};
}
