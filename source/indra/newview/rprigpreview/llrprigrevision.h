// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "llfile.h"
#include "lluuid.h"

#include <algorithm>
#include <atomic>
#include <fstream>
#include <mutex>
#include <string_view>
#include <vector>

namespace RPRigPreview
{
struct Revision
{
    int number = 0;
    std::string path;
    std::string note;
};

struct RevisionHistory
{
    std::vector<Revision> revisions;
    int current = 0;
    std::string notice;
};

inline std::string revisionPath(const std::filesystem::path& path)
{
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

// Serialized on the worker, since two panels may finish an import together.
// Only explicitly chosen source bytes go into this directory.
inline RevisionHistory retainRevision(const std::string& root, const std::string& source,
    std::string_view bytes, const std::string& note, const std::atomic_bool& cancel)
{
    namespace fs = std::filesystem;
    constexpr int maxRevisions = 24;
    constexpr std::uintmax_t totalLimit = 600ull * 1024 * 1024;
    static std::mutex mutex;
    const std::lock_guard lock(mutex);
    RevisionHistory result;
    if (root.empty() || bytes.empty() || cancel.load()) return result;
    try
    {
        const fsyspath directory(root);
        LLUUID key;
        key.generate(source);
        const auto project = directory / key.asString();
        if (fs::is_symlink(directory) || fs::is_symlink(project))
        {
            result.notice = "The revision folder cannot use a symbolic link.";
            return result;
        }
        fs::create_directories(project);
        for (int number = 1; number <= maxRevisions; ++number)
        {
            const auto asset = project / ("revision-" + std::to_string(number) + ".glb");
            if (!fs::is_regular_file(asset) || fs::is_symlink(asset)) continue;
            std::string comment;
            auto notePath = asset;
            notePath.replace_extension(".txt");
            if (!fs::is_symlink(notePath))
            {
                llifstream input(notePath, std::ios::binary);
                char text[361];
                input.getline(text, sizeof(text));
                if (input.gcount() > 0) comment = text;
            }
            result.revisions.push_back({number, revisionPath(asset), std::move(comment)});
        }
        if (cancel.load()) return {};
        if (!result.revisions.empty())
        {
            const auto& previous = result.revisions.back();
            const fsyspath file(previous.path);
            if (fs::file_size(file) == bytes.size())
            {
                llifstream input(file, std::ios::binary);
                std::string existing(bytes.size(), '\0');
                if (input.read(existing.data(), static_cast<std::streamsize>(existing.size())) && bytes == existing)
                {
                    result.current = previous.number;
                    return result;
                }
            }
        }
        const int next = result.revisions.empty() ? 1 : result.revisions.back().number + 1;
        std::uintmax_t used = 0;
        for (const auto& item : fs::recursive_directory_iterator(directory))
        {
            if (cancel.load()) return {};
            if (item.is_regular_file() && !item.is_symlink())
            {
                used += item.file_size();
                if (used > totalLimit) break;
            }
        }
        if (next > maxRevisions || used > totalLimit - bytes.size())
        {
            result.notice = "Revision storage is full. Your imported item can still be previewed.";
            return result;
        }
        const auto asset = project / ("revision-" + std::to_string(next) + ".glb");
        auto staging = asset;
        staging.replace_extension(LLUUID::generateNewID().asString() + ".tmp");
        if (fs::exists(asset) || fs::is_symlink(asset)) return result;
        {
            llofstream output(staging, std::ios::binary);
            output.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
            output.close();
            if (!output || cancel.load())
            {
                fs::remove(staging);
                return result;
            }
        }
        std::error_code error;
        fs::rename(staging, asset, error);
        if (error)
        {
            fs::remove(staging);
            result.notice = "This revision could not be saved to local storage.";
            return result;
        }
        if (!note.empty())
        {
            auto notePath = asset;
            notePath.replace_extension(".txt");
            if (!fs::exists(notePath) && !fs::is_symlink(notePath))
            {
                llofstream output(notePath, std::ios::binary);
                output.write(note.data(), static_cast<std::streamsize>(note.size()));
            }
        }
        result.revisions.push_back({next, revisionPath(asset), note});
        result.current = next;
    }
    catch (const std::exception&)
    {
        result.notice = "Local revision storage could not be read or written.";
    }
    return result;
}
}
