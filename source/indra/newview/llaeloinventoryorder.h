/** The order folders stand in, by the inventory's sorting options.
 * No viewer types here, so the rules are tested on their own.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

namespace AeloInventoryOrder
{
// Received: what people sent you. Standard: the folders every inventory has
// (Animations, Body Parts, Clothing and so on to Textures). Lost: Lost and
// Found. Bin: the trash. Plain: a folder you made.
enum class Kind { Received, Standard, Plain, Lost, Bin };

struct Options
{
    bool newest = false;        // newest first, not by name
    bool foldersByName = false; // folders keep their name order even then
    bool standardTop = true;    // the standard folders stand above your own
};

struct Folder
{
    Kind kind = Kind::Plain;
    long long latest = 0;       // when the newest thing inside it arrived; 0 when not known
};

// The block a folder is in at the first level of the inventory. Deeper down
// every folder is in the one block.
inline int block(Kind kind, bool first, const Options& how)
{
    if (!first) return 2;
    switch (kind)
    {
        case Kind::Received: return 0;
        case Kind::Standard: return how.standardTop ? 1 : 2;
        case Kind::Lost: return how.standardTop ? 1 : 3;
        case Kind::Bin: return 4;
        case Kind::Plain: break;
    }
    return 2;
}

// Below zero: a comes first. Above zero: b does. Zero: their names decide.
inline int order(const Folder& a, const Folder& b, bool first, const Options& how)
{
    const int one = block(a.kind, first, how), two = block(b.kind, first, how);
    if (one != two) return one < two ? -1 : 1;
    // Standard folders on top keep the name order everyone knows them in.
    if (one == 2 && how.newest && !how.foldersByName && a.latest != b.latest) return a.latest > b.latest ? -1 : 1;
    return 0;
}
}
