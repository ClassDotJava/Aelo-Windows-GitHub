/** Local chat media classification. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <string>
#include <string_view>
#include <array>

class LLChatEntry;

namespace AeloChatMedia
{
void registerPlayer();
void chooseGif(LLChatEntry& editor);
// Opens the GIF picker page in the background so the first open is instant.
void warmGifPicker();

inline constexpr std::array<std::string_view, 8> reactions{
    "wave", "heart", "laugh", "applause", "celebrate", "sparkle", "yes", "surprise"
};

inline bool isReaction(std::string_view name)
{
    for (auto id : reactions) if (id == name) return true;
    return false;
}

// Aelo's own reaction GIFs, served by the media service itself.
inline bool firstPartyGif(std::string_view url, std::string_view origin)
{
    constexpr std::string_view prefix = "/static/chat-gifs/", suffix = ".gif";
    if (origin.empty() || !url.starts_with(origin)) return false;
    url.remove_prefix(origin.size());
    if (!url.starts_with(prefix) || !url.ends_with(suffix) ||
        url.size() <= prefix.size() + suffix.size()) return false;
    return isReaction(url.substr(prefix.size(), url.size() - prefix.size() - suffix.size()));
}

inline std::string_view notoEmoji(std::string_view url)
{
    constexpr std::string_view host = "https://fonts.gstatic.com/s/e/notoemoji/latest/";
    constexpr std::string_view suffix = "/512.gif";
    if (!url.starts_with(host) || !url.ends_with(suffix) || url.size() <= host.size() + suffix.size()) return {};
    const auto code = url.substr(host.size(), url.size() - host.size() - suffix.size());
    if (code.size() > 24 || code.find_first_not_of("0123456789abcdef_") != code.npos) return {};
    return code;
}

enum class Kind { None, Image, Video, YouTube, Twitch, Vimeo };

struct Link
{
    Kind kind = Kind::None;
    std::string host;
    std::string source;
    size_t textStart = 0;
    size_t textLength = 0;

    bool isGif() const { return kind == Kind::Image && std::string_view(source).substr(0, source.find('?')).ends_with(".gif"); }
};

inline bool isIdentifier(std::string_view text, size_t minimum, size_t maximum, bool digits = false)
{
    return text.size() >= minimum && text.size() <= maximum &&
        text.find_first_not_of(digits ? "0123456789" : "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_") == text.npos;
}

inline bool isHost(std::string_view host)
{
    return !host.empty() && host.find('.') != host.npos &&
        host.front() != '.' && host.back() != '.' && host.find("..") == host.npos &&
        host.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-") == host.npos;
}

inline bool approvedOrigin(std::string_view value)
{
    return value.size() <= 253 && value.substr(0, 8) == "https://" &&
        isHost(value.substr(8)) && value.back() >= 'a' && value.back() <= 'z';
}

inline bool giphyMedia(std::string_view host)
{
    return host == "media.giphy.com" || host == "i.giphy.com" ||
        (host.size() == 16 && host.starts_with("media") && host[5] >= '0' && host[5] <= '9' &&
         host.substr(6) == ".giphy.com");
}

inline bool klipyMedia(std::string_view host)
{
    return host == "static.klipy.com" || host == "static1.klipy.com" || host == "static2.klipy.com";
}

inline Link classify(std::string_view url, std::string_view origin = {})
{
    if (url.size() > 500 || url.substr(0, 8) != "https://" ||
        url.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789:/._-?=&~%+") != url.npos)
        return {};

    const auto hostEnd = url.find('/', 8);
    if (hostEnd == url.npos) return {};
    const auto host = url.substr(8, hostEnd - 8);
    if (!isHost(host)) return {};
    const auto tail = url.substr(hostEnd);
    const auto queryAt = tail.find('?');
    const auto path = tail.substr(0, queryAt);
    constexpr std::string_view reactionPath = "/static/chat-gifs/";
    if (queryAt == tail.npos && (url.substr(0, hostEnd) == origin ||
        host == "watch.aeloviewer.com" ||
        host == "aelo-watch-together-production.up.railway.app") && // shared before the move
        path.starts_with(reactionPath) && path.ends_with(".gif") &&
        isReaction(path.substr(reactionPath.size(), path.size() - reactionPath.size() - 4)))
        return { Kind::Image, std::string(host), std::string(url) };

    constexpr std::string_view notoPath = "/s/e/notoemoji/latest/";
    constexpr std::string_view notoGif = "/512.gif";
    if (host == "fonts.gstatic.com" && queryAt == tail.npos && path.starts_with(notoPath) &&
        path.ends_with(notoGif) && path.size() > notoPath.size() + notoGif.size())
    {
        const auto code = path.substr(notoPath.size(), path.size() - notoPath.size() - notoGif.size());
        if (code.size() <= 24 && code.find_first_not_of("0123456789abcdef_") == code.npos)
            return { Kind::Image, std::string(host), std::string(url) };
    }
    if (giphyMedia(host) && path.find('%') == path.npos && path.find("..") == path.npos &&
        (path.starts_with("/media/") || host == "i.giphy.com") && path.ends_with(".gif"))
        return { Kind::Image, std::string(host), std::string(url) };
    if (klipyMedia(host) && path.find('%') == path.npos && path.find("..") == path.npos && path.ends_with(".gif"))
        return { Kind::Image, std::string(host), std::string(url) };

    if (host == "www.youtube.com" || host == "youtube.com" || host == "m.youtube.com" || host == "youtu.be")
    {
        std::string_view id;
        if (host == "youtu.be") id = path.substr(1);
        else if (path == "/watch" && queryAt != tail.npos)
        {
            auto parameters = tail.substr(queryAt + 1);
            while (!parameters.empty())
            {
                const auto separator = parameters.find('&');
                const auto parameter = parameters.substr(0, separator);
                if (parameter.substr(0, 2) == "v=") { id = parameter.substr(2); break; }
                if (separator == parameters.npos) break;
                parameters.remove_prefix(separator + 1);
            }
        }
        else if (path.substr(0, 8) == "/shorts/") id = path.substr(8);
        else if (path.substr(0, 7) == "/embed/") id = path.substr(7);
        else if (path.substr(0, 6) == "/live/") id = path.substr(6);
        if (isIdentifier(id, 11, 11))
            return { Kind::YouTube, "youtube.com", "https://www.youtube.com/watch?v=" + std::string(id) };
        return {};
    }

    // Direct media cards use stable, unsigned URLs from approved media hosts.
    if (queryAt != tail.npos) return {};
    if (host == "vimeo.com" || host == "www.vimeo.com" || host == "player.vimeo.com")
    {
        const auto id = host == "player.vimeo.com" && path.substr(0, 7) == "/video/" ? path.substr(7) : path.substr(1);
        if (isIdentifier(id, 1, 12, true))
            return { Kind::Vimeo, "vimeo.com", "https://vimeo.com/" + std::string(id) };
        return {};
    }
    if (host == "twitch.tv" || host == "www.twitch.tv")
    {
        const bool recorded = path.substr(0, 8) == "/videos/";
        const auto id = path.substr(recorded ? 8 : 1);
        if (isIdentifier(id, recorded ? 1 : 3, recorded ? 20 : 25, recorded) &&
            id != "directory" && id != "downloads" && id != "settings")
            return { Kind::Twitch, "twitch.tv", "https://www.twitch.tv" + std::string(path) };
        return {};
    }

    if (host != "upload.wikimedia.org" && host != "media.w3.org") return {};
    const auto extensionAt = path.rfind('.');
    if (extensionAt == path.npos) return {};
    const auto extension = path.substr(extensionAt);
    if (extension == ".gif" || extension == ".webp")
        return { Kind::Image, std::string(host), std::string(url) };
    if (extension == ".mp4" || extension == ".webm")
        return { Kind::Video, std::string(host), std::string(url) };
    return {};
}

// Percent-escapes a value for a query string.
inline std::string escapeQuery(std::string_view text)
{
    static constexpr char digits[] = "0123456789ABCDEF";
    std::string out;
    out.reserve(text.size() * 3);
    for (const unsigned char c : text)
    {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~')
            out += char(c);
        else
        {
            out += '%';
            out += digits[c >> 4];
            out += digits[c & 15];
        }
    }
    return out;
}

// Where the viewer downloads a GIF to draw it itself. Every GIF comes through
// Aelo's media service, so GIPHY and KLIPY never see who is reading the chat.
inline std::string inlineGifUrl(std::string_view source, std::string_view origin)
{
    if (!approvedOrigin(origin)) return {};
    if (firstPartyGif(source, origin)) return std::string(source);
    const auto emoji = notoEmoji(source);
    if (!emoji.empty()) return std::string(origin) + "/v1/chat/emoji/" + std::string(emoji) + ".gif";
    const auto link = classify(source);
    if (link.isGif() && (giphyMedia(link.host) || klipyMedia(link.host)))
        return std::string(origin) + "/v1/chat/media?u=" + escapeQuery(source);
    return {};
}

// The 11-character video ID of a YouTube card.
inline std::string youtubeId(const Link& link)
{
    constexpr std::string_view prefix = "https://www.youtube.com/watch?v=";
    const std::string_view source(link.source);
    if (link.kind != Kind::YouTube || !source.starts_with(prefix)) return {};
    const auto id = source.substr(prefix.size());
    return isIdentifier(id, 11, 11) ? std::string(id) : std::string();
}

inline Link classifyMessage(std::string_view message, std::string_view origin)
{
    constexpr std::string_view delimiters = " \t\r\n<>\"";
    for (size_t pos = message.find("https://"); pos != message.npos;)
    {
        const auto end = message.find_first_of(delimiters, pos);
        auto candidate = message.substr(pos, end == message.npos ? end : end - pos);
        while (!candidate.empty() && std::string_view(".,;!)]}").find(candidate.back()) != candidate.npos)
            candidate.remove_suffix(1);
        if (pos == 0 || delimiters.find(message[pos - 1]) != message.npos || message[pos - 1] == '(')
        {
            auto link = classify(candidate, origin);
            if (link.kind != Kind::None)
            {
                link.textStart = pos;
                link.textLength = candidate.size();
                return link;
            }
        }
        if (end == message.npos) break;
        pos = message.find("https://", end);
    }
    return {};
}

inline std::string withoutMediaLink(std::string message, const Link& link)
{
    if (link.textLength == 0 || link.textStart >= message.size()) return message;
    size_t start = link.textStart;
    size_t length = link.textLength;
    if (start > 0 && start + length < message.size() &&
        ((message[start - 1] == '<' && message[start + length] == '>') ||
         (message[start - 1] == '(' && message[start + length] == ')') ||
         (message[start - 1] == '"' && message[start + length] == '"')))
    {
        --start;
        length += 2;
    }
    if (start > 0 && message[start - 1] == ' ' && start + length < message.size() &&
        std::string_view(" .,;!?").find(message[start + length]) != std::string_view::npos)
    {
        --start;
        ++length;
    }
    message.erase(start, length);
    if (message.find_first_not_of(" \t\r\n.,;!?)]}") == message.npos) return {};
    const auto first = message.find_first_not_of(" \t\r\n");
    message.erase(0, first);
    message.erase(message.find_last_not_of(" \t\r\n") + 1);
    return message;
}
}
