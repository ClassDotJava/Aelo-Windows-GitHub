/** Decorator Mode's projects: the furniture each one holds, how it is sorted and where it stands.
 * Plain data and arithmetic with no viewer types, so it can be tested on its own. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <string>
#include <vector>

namespace AeloDecoratorStore
{
constexpr int kMostProjects = 64, kMostCategories = 24, kMostPieces = 2000, kMostCopies = 64, kMostLayouts = 24;
constexpr std::size_t kMostName = 63, kMostText = 4u * 1024u * 1024u;

struct Stand { double x = 0., y = 0., z = 0.; float qx = 0.f, qy = 0.f, qz = 0.f, qw = 1.f; };
struct Copy { std::string object, region; Stand at; }; // one copy standing in the world
struct Piece
{
    std::string item, name;  // the inventory item, and what it is called
    int category = 0;
    int land = 0;            // land one copy uses, once it has been seen standing
    float wide = 0.f, deep = 0.f, high = 0.f;
    float cx = 0.f, cy = 0.f, cz = 0.f; // the middle of its box, seen from the point it is moved by
    bool single = false;     // no-copy: there is only this one
    std::vector<Copy> out;
};
// One piece's place in a layout. The piece is what counts: the copy that stood there may be long gone.
struct Spot { std::string item, object, region; Stand at; };
struct Layout { std::string name; std::vector<Spot> spots; };
struct Project
{
    std::string name;
    std::vector<std::string> categories;
    std::vector<Piece> pieces;
    std::vector<Layout> layouts;
};
struct Book { std::vector<Project> projects; int open = 0; };

namespace Detail
{
inline bool letter(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0; }
// A key that starts with '=' has to stand as a word of its own; a plural s is fine.
inline bool has(const std::string& text, const char* key)
{
    const bool whole = key[0] == '=';
    const std::string want(key + (whole ? 1 : 0));
    for (std::size_t at = text.find(want); at != std::string::npos; at = text.find(want, at + 1))
    {
        if (!whole) return true;
        std::size_t end = at + want.size();
        if (end < text.size() && text[end] == 's') ++end;
        if ((at == 0 || !letter(text[at - 1])) && (end >= text.size() || !letter(text[end]))) return true;
    }
    return false;
}
inline std::vector<std::string> split(const std::string& line)
{
    std::vector<std::string> out(1);
    for (const char c : line) if (c == '\t') out.emplace_back(); else out.back() += c;
    return out;
}
inline long long whole(const std::string& text) { return std::strtoll(text.c_str(), nullptr, 10); }
inline std::string thousandths(double value) { return std::to_string(static_cast<long long>(value * 1000. + (value < 0. ? -.5 : .5))); }
inline std::string stand(const Stand& at)
{
    return thousandths(at.x) + "\t" + thousandths(at.y) + "\t" + thousandths(at.z) + "\t" + thousandths(at.qx * 100.) + "\t" + thousandths(at.qy * 100.) + "\t" +
           thousandths(at.qz * 100.) + "\t" + thousandths(at.qw * 100.);
}
inline Stand stand(const std::vector<std::string>& part, std::size_t from)
{
    Stand at;
    at.x = double(whole(part[from])) / 1000.;
    at.y = double(whole(part[from + 1])) / 1000.;
    at.z = double(whole(part[from + 2])) / 1000.;
    at.qx = float(whole(part[from + 3])) / 100000.f;
    at.qy = float(whole(part[from + 4])) / 100000.f;
    at.qz = float(whole(part[from + 5])) / 100000.f;
    at.qw = float(whole(part[from + 6])) / 100000.f;
    return at;
}
}

inline std::string lower(std::string text)
{
    for (auto& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

// A name fit to keep: one line, no stray spaces, not too long.
inline std::string tidy(const std::string& text)
{
    std::string out;
    for (const char c : text)
    {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 32 || u == 127) { if (!out.empty() && out.back() != ' ') out += ' '; }
        else if (c != ' ' || (!out.empty() && out.back() != ' ')) out += c;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    if (out.size() > kMostName)
    {
        out.resize(kMostName);
        // Never half of a letter that takes more than one byte.
        while (!out.empty() && (static_cast<unsigned char>(out.back()) & 0xC0) == 0x80) out.pop_back();
        if (!out.empty() && static_cast<unsigned char>(out.back()) >= 0xC0) out.pop_back();
    }
    return out;
}

// An id as the viewer writes it, and nothing else.
inline std::string id(const std::string& text)
{
    std::string out;
    for (const char c : text) if (out.size() < 36 && (std::isxdigit(static_cast<unsigned char>(c)) || c == '-')) out += c;
    return out;
}

inline const std::vector<std::string>& usual()
{
    static const std::vector<std::string> names{"Seating", "Tables", "Beds", "Lighting", "Rugs", "Plants", "Storage", "Art", "Other"};
    return names;
}

// Where a piece belongs by its name, as a place in usual(). Lamps before tables, so a table lamp is a lamp.
inline int sorted(const std::string& name)
{
    struct Group { int at; std::vector<const char*> keys; };
    static const std::vector<Group> groups{
        {3, {"lamp", "lantern", "chandelier", "sconce", "candle", "lights", "lighting", "=bulb"}},
        {7, {"painting", "=picture", "=frame", "framed", "poster", "mirror", "sculpture", "statue", "canvas", "wall art", "clock", "tapestry"}},
        {4, {"=rug", "carpet", "=mat", "=runner", "doormat"}},
        {5, {"plant", "=palm", "fern", "=tree", "flower", "succulent", "cactus", "=ivy", "bouquet", "monstera", "=bush"}},
        {2, {"=bed", "daybed", "crib", "=bunk", "mattress", "hammock"}},
        {1, {"table", "desk", "nightstand"}},
        {0, {"sofa", "couch", "chair", "stool", "bench", "pouf", "ottoman", "loveseat", "sectional", "recliner", "=seat", "beanbag"}},
        {6, {"shelf", "shelves", "bookcase", "cabinet", "dresser", "wardrobe", "drawer", "=chest", "crate", "basket", "sideboard", "=rack", "console", "closet", "=trunk"}},
    };
    const std::string text = lower(name);
    for (const auto& group : groups)
        for (const char* key : group.keys) if (Detail::has(text, key)) return group.at;
    return int(usual().size()) - 1;
}

// The category with this name, made if the project has none like it. -1 when it cannot be.
inline int category(Project& project, const std::string& name)
{
    const std::string clean = tidy(name);
    if (clean.empty()) return -1;
    for (std::size_t i = 0; i < project.categories.size(); ++i) if (lower(project.categories[i]) == lower(clean)) return int(i);
    if (int(project.categories.size()) >= kMostCategories) return -1;
    project.categories.push_back(clean);
    return int(project.categories.size()) - 1;
}

inline int sortInto(Project& project, const std::string& name) { return category(project, usual()[std::size_t(sorted(name))]); }

inline Project* current(Book& book)
{
    if (book.projects.empty()) return nullptr;
    book.open = std::clamp(book.open, 0, int(book.projects.size()) - 1);
    return &book.projects[std::size_t(book.open)];
}

// A new project, opened. -1 when there are too many.
inline int addProject(Book& book, const std::string& name)
{
    if (int(book.projects.size()) >= kMostProjects) return -1;
    Project project;
    project.name = tidy(name);
    if (project.name.empty()) project.name = "Project " + std::to_string(book.projects.size() + 1);
    book.projects.push_back(project);
    book.open = int(book.projects.size()) - 1;
    return book.open;
}

inline bool removeProject(Book& book, int index)
{
    if (index < 0 || index >= int(book.projects.size())) return false;
    book.projects.erase(book.projects.begin() + index);
    if (book.open > index || book.open >= int(book.projects.size())) book.open = std::max(0, book.open - 1);
    return true;
}

inline Piece* find(Project& project, const std::string& item)
{
    for (auto& piece : project.pieces) if (piece.item == item) return &piece;
    return nullptr;
}
inline const Piece* find(const Project& project, const std::string& item)
{
    for (const auto& piece : project.pieces) if (piece.item == item) return &piece;
    return nullptr;
}

// Adds a piece once. Without a category it is sorted by its name.
inline bool add(Project& project, const std::string& item, const std::string& name, int where = -1, bool single = false)
{
    const std::string clean = id(item);
    if (clean.size() != 36 || find(project, clean) || int(project.pieces.size()) >= kMostPieces) return false;
    Piece piece;
    piece.item = clean;
    piece.name = tidy(name);
    if (piece.name.empty()) piece.name = "Furniture";
    piece.single = single;
    piece.category = where >= 0 && where < int(project.categories.size()) ? where : sortInto(project, piece.name);
    if (piece.category < 0) piece.category = 0;
    if (project.categories.empty()) project.categories.push_back(usual().back());
    project.pieces.push_back(piece);
    return true;
}

// The same piece under a new inventory item: something you can't copy comes back from the world as one.
inline bool rebind(Project& project, const std::string& from, const std::string& to)
{
    Piece* piece = find(project, from);
    if (!piece || to.size() != 36 || find(project, to)) return false;
    piece->item = to;
    for (auto& layout : project.layouts)
        for (auto& spot : layout.spots) if (spot.item == from) spot.item = to;
    return true;
}

inline bool remove(Project& project, const std::string& item)
{
    const auto it = std::find_if(project.pieces.begin(), project.pieces.end(), [&](const Piece& piece) { return piece.item == item; });
    if (it == project.pieces.end()) return false;
    project.pieces.erase(it);
    for (auto& layout : project.layouts)
        layout.spots.erase(std::remove_if(layout.spots.begin(), layout.spots.end(), [&](const Spot& spot) { return spot.item == item; }), layout.spots.end());
    return true;
}

inline bool move(Project& project, const std::string& item, int where)
{
    auto* piece = find(project, item);
    if (!piece || where < 0 || where >= int(project.categories.size()) || piece->category == where) return false;
    piece->category = where;
    return true;
}

// Its pieces go to Other. Other itself can only go once it is empty.
inline bool removeCategory(Project& project, int index)
{
    if (index < 0 || index >= int(project.categories.size())) return false;
    const bool used = std::any_of(project.pieces.begin(), project.pieces.end(), [&](const Piece& piece) { return piece.category == index; });
    int other = -1;
    if (used)
    {
        if (lower(project.categories[std::size_t(index)]) == "other") return false;
        other = category(project, usual().back());
        if (other < 0) return false;
    }
    for (auto& piece : project.pieces) if (piece.category == index) piece.category = other;
    project.categories.erase(project.categories.begin() + index);
    for (auto& piece : project.pieces) if (piece.category > index) --piece.category;
    return true;
}

inline int count(const Project& project, int where)
{
    return int(std::count_if(project.pieces.begin(), project.pieces.end(), [&](const Piece& piece) { return where < 0 || piece.category == where; }));
}
inline int copies(const Project& project)
{
    int out = 0;
    for (const auto& piece : project.pieces) out += int(piece.out.size());
    return out;
}
// Pieces with no copy standing anywhere.
inline int boxed(const Project& project)
{
    return int(std::count_if(project.pieces.begin(), project.pieces.end(), [](const Piece& piece) { return piece.out.empty(); }));
}
inline int land(const Project& project)
{
    int out = 0;
    for (const auto& piece : project.pieces) out += piece.land * int(piece.out.size());
    return out;
}

inline Piece* owner(Project& project, const std::string& object)
{
    for (auto& piece : project.pieces)
        for (const auto& copy : piece.out) if (copy.object == object) return &piece;
    return nullptr;
}

// A copy of this piece now stands in the world.
inline bool stand(Project& project, const std::string& item, const Copy& copy)
{
    auto* piece = find(project, item);
    if (!piece || id(copy.object).size() != 36 || owner(project, copy.object) || int(piece->out.size()) >= kMostCopies) return false;
    piece->out.push_back(copy);
    return true;
}

// That copy was taken or deleted. Layouts keep its place, so the piece can be put back there.
inline bool gone(Project& project, const std::string& object)
{
    bool found = false;
    for (auto& piece : project.pieces)
    {
        const auto last = std::remove_if(piece.out.begin(), piece.out.end(), [&](const Copy& copy) { return copy.object == object; });
        found = found || last != piece.out.end();
        piece.out.erase(last, piece.out.end());
    }
    return found;
}

// Remembers where everything stands now. The same name again replaces that layout.
inline int keep(Project& project, const std::string& name)
{
    Layout layout;
    layout.name = tidy(name);
    if (layout.name.empty()) layout.name = "Layout " + std::to_string(project.layouts.size() + 1);
    for (const auto& piece : project.pieces)
        for (const auto& copy : piece.out) layout.spots.push_back({piece.item, copy.object, copy.region, copy.at});
    for (std::size_t i = 0; i < project.layouts.size(); ++i)
        if (lower(project.layouts[i].name) == lower(layout.name)) { project.layouts[i] = layout; return int(i); }
    if (int(project.layouts.size()) >= kMostLayouts) return -1;
    project.layouts.push_back(layout);
    return int(project.layouts.size()) - 1;
}

// Which standing copy goes to which place of a layout, one answer for each of its spots: the copy it was
// saved from while that still stands, otherwise the nearest spare copy of the same piece. Nothing where
// the piece has to come out of the inventory. `to` is where each spot is headed.
inline std::vector<std::string> claims(const Project& project, const Layout& layout, const std::vector<Stand>& to)
{
    std::vector<std::string> out(layout.spots.size());
    std::vector<std::string> taken;
    const auto spare = [&](const std::string& object) { return std::find(taken.begin(), taken.end(), object) == taken.end(); };
    for (std::size_t i = 0; i < layout.spots.size(); ++i)
    {
        const auto& spot = layout.spots[i];
        const Piece* piece = find(project, spot.item);
        if (!piece || spot.object.empty() || !spare(spot.object)) continue;
        if (std::any_of(piece->out.begin(), piece->out.end(), [&](const Copy& copy) { return copy.object == spot.object; }))
        {
            out[i] = spot.object;
            taken.push_back(spot.object);
        }
    }
    for (std::size_t i = 0; i < layout.spots.size(); ++i)
    {
        if (!out[i].empty()) continue;
        const Piece* piece = find(project, layout.spots[i].item);
        if (!piece) continue;
        const Stand& goal = i < to.size() ? to[i] : layout.spots[i].at;
        const Copy* best = nullptr;
        double least = 0.;
        for (const auto& copy : piece->out)
        {
            if (!spare(copy.object)) continue;
            const double dx = copy.at.x - goal.x, dy = copy.at.y - goal.y, dz = copy.at.z - goal.z, apart = dx * dx + dy * dy + dz * dz;
            if (!best || apart < least) { best = &copy; least = apart; }
        }
        if (!best) continue;
        out[i] = best->object;
        taken.push_back(best->object);
    }
    return out;
}

inline bool dropLayout(Project& project, int index)
{
    if (index < 0 || index >= int(project.layouts.size())) return false;
    project.layouts.erase(project.layouts.begin() + index);
    return true;
}

// The list a client can read: every piece, how many stand, and the land they use.
inline std::string sheet(const Project& project)
{
    std::string out = project.name + "\n";
    for (std::size_t c = 0; c < project.categories.size(); ++c)
    {
        bool headed = false;
        for (const auto& piece : project.pieces)
        {
            if (piece.category != int(c)) continue;
            if (!headed) { out += "\n" + project.categories[c] + "\n"; headed = true; }
            out += "  " + piece.name + " x" + std::to_string(piece.out.size());
            if (piece.land > 0 && !piece.out.empty()) out += ", " + std::to_string(piece.land * int(piece.out.size())) + " land";
            out += "\n";
        }
    }
    out += "\n" + std::to_string(copies(project)) + " standing, " + std::to_string(land(project)) + " land\n";
    return out;
}

// ---------------------------------------------------------------- kept as text, a line for each thing

inline std::string encode(const Book& book)
{
    std::string out = "aelo-decorator\t1\nopen\t" + std::to_string(book.open) + "\n";
    for (const auto& project : book.projects)
    {
        out += "project\t" + tidy(project.name) + "\n";
        for (const auto& name : project.categories) out += "category\t" + tidy(name) + "\n";
        for (const auto& piece : project.pieces)
        {
            out += "piece\t" + id(piece.item) + "\t" + std::to_string(piece.category) + "\t" + std::to_string(piece.land) + "\t" + Detail::thousandths(piece.wide) + "\t" +
                   Detail::thousandths(piece.deep) + "\t" + Detail::thousandths(piece.high) + "\t" + (piece.single ? "1" : "0") + "\t" + tidy(piece.name) + "\n";
            if (piece.wide > 0.f) out += "box\t" + Detail::thousandths(piece.cx) + "\t" + Detail::thousandths(piece.cy) + "\t" + Detail::thousandths(piece.cz) + "\n";
            for (const auto& copy : piece.out) out += "out\t" + id(copy.object) + "\t" + id(copy.region) + "\t" + Detail::stand(copy.at) + "\n";
        }
        for (const auto& layout : project.layouts)
        {
            out += "layout\t" + tidy(layout.name) + "\n";
            // The copy first and the piece after it, as files from before pieces were kept only have the copy.
            for (const auto& spot : layout.spots)
                out += "spot\t" + id(spot.object) + "\t" + Detail::stand(spot.at) + "\t" + id(spot.item) + "\t" + id(spot.region) + "\n";
        }
    }
    return out;
}

// Reads what encode wrote. Anything it does not know is left out, and it never trusts a number.
inline bool decode(const std::string& text, Book& book)
{
    book = Book();
    if (text.size() > kMostText || text.rfind("aelo-decorator\t", 0) != 0) return false;
    Project* project = nullptr;
    Piece* piece = nullptr;
    Layout* layout = nullptr;
    std::size_t from = 0;
    while (from < text.size())
    {
        std::size_t end = text.find('\n', from);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(from, end - from);
        from = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto part = Detail::split(line);
        const std::string& kind = part[0];
        if (kind == "open" && part.size() >= 2) book.open = int(std::clamp(Detail::whole(part[1]), 0LL, 1000LL));
        else if (kind == "project" && part.size() >= 2)
        {
            piece = nullptr;
            layout = nullptr;
            if (int(book.projects.size()) >= kMostProjects) { project = nullptr; continue; }
            book.projects.emplace_back();
            project = &book.projects.back();
            project->name = tidy(part[1]);
            if (project->name.empty()) project->name = "Project " + std::to_string(book.projects.size());
        }
        else if (!project) continue;
        else if (kind == "category" && part.size() >= 2) category(*project, part[1]);
        else if (kind == "piece" && part.size() >= 9)
        {
            piece = nullptr;
            const std::string item = id(part[1]);
            if (item.size() != 36 || find(*project, item) || int(project->pieces.size()) >= kMostPieces) continue;
            if (project->categories.empty()) project->categories.push_back(usual().back());
            project->pieces.emplace_back();
            piece = &project->pieces.back();
            piece->item = item;
            piece->category = int(std::clamp(Detail::whole(part[2]), 0LL, static_cast<long long>(project->categories.size()) - 1));
            piece->land = int(std::clamp(Detail::whole(part[3]), 0LL, 100000LL));
            piece->wide = float(std::clamp(Detail::whole(part[4]), 0LL, 256000LL)) / 1000.f;
            piece->deep = float(std::clamp(Detail::whole(part[5]), 0LL, 256000LL)) / 1000.f;
            piece->high = float(std::clamp(Detail::whole(part[6]), 0LL, 256000LL)) / 1000.f;
            piece->single = part[7] == "1";
            piece->name = tidy(part[8]);
            if (piece->name.empty()) piece->name = "Furniture";
        }
        else if (kind == "box" && part.size() >= 4 && piece)
        {
            piece->cx = float(std::clamp(Detail::whole(part[1]), -256000LL, 256000LL)) / 1000.f;
            piece->cy = float(std::clamp(Detail::whole(part[2]), -256000LL, 256000LL)) / 1000.f;
            piece->cz = float(std::clamp(Detail::whole(part[3]), -256000LL, 256000LL)) / 1000.f;
        }
        else if (kind == "out" && part.size() >= 10 && piece)
        {
            Copy copy;
            copy.object = id(part[1]);
            copy.region = id(part[2]);
            copy.at = Detail::stand(part, 3);
            if (copy.object.size() == 36 && !owner(*project, copy.object) && int(piece->out.size()) < kMostCopies) piece->out.push_back(copy);
        }
        else if (kind == "layout" && part.size() >= 2)
        {
            layout = nullptr;
            if (int(project->layouts.size()) >= kMostLayouts) continue;
            project->layouts.emplace_back();
            layout = &project->layouts.back();
            layout->name = tidy(part[1]);
            if (layout->name.empty()) layout->name = "Layout " + std::to_string(project->layouts.size());
        }
        else if (kind == "spot" && part.size() >= 9 && layout)
        {
            Spot spot;
            spot.object = id(part[1]);
            spot.at = Detail::stand(part, 2);
            if (part.size() >= 11)
            {
                spot.item = id(part[9]);
                spot.region = id(part[10]);
            }
            else if (const Piece* whose = owner(*project, spot.object)) spot.item = whose->item;
            // A place is worth keeping as long as its piece is still in the project.
            if (find(*project, spot.item) && layout->spots.size() < std::size_t(kMostPieces)) layout->spots.push_back(spot);
        }
    }
    if (book.projects.empty()) book.open = 0;
    else book.open = std::clamp(book.open, 0, int(book.projects.size()) - 1);
    return true;
}
}
