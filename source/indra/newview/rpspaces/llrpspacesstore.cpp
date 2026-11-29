/** Atomic versioned metadata files, with one validated backup. LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llrpspacesstore.h"
#include "llrpspacesxml.h"
#include "llsdserialize.h"
#include "llfile.h"
#include "workqueue.h"
#include <fstream>
#include <filesystem>
#include <sstream>
#include <map>
#include <memory>
#include <mutex>
#include <atomic>

namespace RPSpaces::Store
{
namespace
{
std::filesystem::path nativePath(const std::string &value)
{
    return std::filesystem::path(std::u8string(value.begin(), value.end()));
}

struct Writer
{
    std::mutex lock;
    std::atomic<unsigned> newest{0};
};
// Touched only on the viewer thread; workers hold the per-path gate, not this
// map. Main-thread calls never wait for disk I/O or a worker's mutex.
std::map<std::string, std::shared_ptr<Writer>> writers;
struct Result
{
    bool ok = false;
    Document document;
    std::string error;
};
Result load(const std::string &path, bool portable)
{
    Result result;
    llifstream input(nativePath(path), std::ios::binary | std::ios::ate);
    if (!input)
    {
        result.error = "No saved Spaces file.";
        return result;
    }
    const auto bytes = input.tellg();
    if (bytes <= 0 || bytes > std::streamoff(RPSpacesPolicy::maxFileBytes))
    {
        result.error = "Spaces file exceeds 1 MiB.";
        return result;
    }
    input.seekg(0);
    std::string encoded(std::size_t(bytes), '\0');
    if (!input.read(encoded.data(), std::streamsize(bytes)) || !RPSpacesPolicy::xmlEnvelope(encoded))
    {
        result.error = "Invalid or excessively nested Spaces XML.";
        return result;
    }
    std::istringstream document(encoded);
    LLSD data;
    if (LLSDSerialize::fromXML(data, document, false) < 0)
    {
        result.error = "Unreadable Spaces file.";
        return result;
    }
    result.ok = parse(data, result.document, result.error, portable);
    return result;
}
} // namespace
void read(const std::string &path, bool portable, Read callback)
{
    auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker)
    {
        callback(false, {}, "Background storage is unavailable.");
        return;
    }
    if (!main->postTo(
            worker,
            [path, portable] {
                auto result = load(path, portable);
                if (!result.ok && !portable)
                {
                    auto backup = load(path + ".bak", false);
                    if (backup.ok)
                    {
                        backup.error = "Recovered the previous valid Spaces file.";
                        return backup;
                    }
                }
                return result;
            },
            [callback](Result result) {
                callback(result.ok, std::move(result.document), std::move(result.error));
            }))
        callback(false, {}, "Could not queue the Spaces read.");
}
void write(const std::string &path, const LLSD &data, Written callback, bool backup)
{
    auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker)
    {
        callback(false, "Background storage is unavailable.");
        return;
    }
    auto &entry = writers[path];
    if (!entry)
        entry = std::make_shared<Writer>();
    const auto writer = entry;
    const unsigned previous = writer->newest.fetch_add(1), request = previous + 1;
    if (!main->postTo(
            worker,
            [path, data, backup, writer, request] {
                const std::lock_guard<std::mutex> guard(writer->lock);
                if (writer->newest.load() != request)
                    return std::string();
                std::ostringstream encoded;
                LLSDSerialize::toPrettyXML(data, encoded);
                const auto bytes = encoded.str();
                if (bytes.size() > RPSpacesPolicy::maxFileBytes)
                    return std::string("Spaces metadata exceeds 1 MiB.");
                const auto temporary = path + ".tmp";
                llofstream output(nativePath(temporary), std::ios::binary | std::ios::trunc);
                if (!output || !output.write(bytes.data(), std::streamsize(bytes.size())) || !output.flush())
                    return std::string("Could not write the Spaces file.");
                output.close();
                if (backup)
                {
                    auto previous = load(path, false);
                    if (previous.ok)
                    {
                        // Preserve only a validated prior version. Never replace the valid
                        // backup with a damaged interrupted primary file.
                        llifstream source(nativePath(path), std::ios::binary);
                        llofstream target(nativePath(path + ".bak.tmp"), std::ios::binary | std::ios::trunc);
                        target << source.rdbuf();
                        target.flush();
                        if (!target.good())
                            return std::string("Could not save the Spaces backup.");
                        target.close();
                        if (LLFile::rename(nativePath(path + ".bak.tmp"), nativePath(path + ".bak")) != 0)
                            return std::string("Could not replace the Spaces backup.");
                    }
                }
                // The pinned LLFile wrapper uses std::filesystem::rename, including
                // atomic replacement of a regular destination. Never remove it first.
                if (LLFile::rename(nativePath(temporary), nativePath(path)) != 0)
                    return std::string("Could not replace the Spaces file.");
                return std::string();
            },
            [callback, path, writer, request](std::string error) {
                if (writer->newest.load() == request)
                {
                    const auto found = writers.find(path);
                    if (found != writers.end() && found->second == writer)
                        writers.erase(found);
                }
                callback(error.empty(), std::move(error));
            }))
    {
        writer->newest.store(previous);
        if (previous == 0)
            writers.erase(path);
        callback(false, "Could not queue the Spaces write.");
    }
}
} // namespace RPSpaces::Store
