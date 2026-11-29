/** The beginner tour's lessons. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Plain data, no viewer dependencies. Each lesson can point the spotlight at a
 * control (target) and open a window first (open), and can offer one button
 * that opens a tool (action/actionWindow). Targets:
 *   rail:<back|forward|home|search|people|inventory|map|menu>  the left rail
 *   bar:<profile|compass|favorite|search|tools|notifications>  the top bar
 *   tool:<command>                                            a docked tool
 *   floater:<name>[/<child>]   a window, or a named part of it; "inventory"
 *                              means whichever inventory window is in use
 * An empty target is a "try it" lesson: no spotlight, the world stays usable.
 * Nothing here buys, wears, sends, teleports or changes settings. */
#pragma once
#include <array>
#include <cstddef>

namespace AeloTourScript
{
struct Lesson
{
    const char* section;
    const char* title;
    const char* body;
    const char* target;
    const char* open;          // a window to open when the lesson starts, or ""
    const char* action;        // a button label, or ""
    const char* actionWindow;  // what that button opens
};

inline constexpr std::array<const char*, 6> sections{"Welcome", "Getting around", "Chat & friends", "Inventory", "Your avatar", "Aelo"};

inline constexpr Lesson lessons[] = {
    // Welcome
    {"Welcome", "Hi, I'm Aelo!",
     "I'll show you how Second Life works, and how to get the most out of this viewer.\n\nWhen something lights up, that's what I'm talking about, and you can click it. Press Next to continue, or Skip any time. Help > Beginner tour brings me back.",
     "", "", "", ""},

    // Getting around
    {"Getting around", "Walking",
     "First click on the world, so your keys move your avatar instead of typing into a chat box.\n\nThen walk with W A S D or the arrow keys. Double-tap W, or press Ctrl+R, to run. Give it a try now!",
     "", "", "", ""},
    {"Getting around", "Jumping and flying",
     "Press E or Page Up to jump. Press F (or Home) to start flying, then E goes up and C goes down.\n\nPress F again to land. Some places don't allow flying; you'll see a no-fly sign at the top.",
     "", "", "", ""},
    {"Getting around", "Looking around",
     "Hold Alt and click anything to point the camera at it. Keep holding Alt and drag to circle around it; the scroll wheel zooms.\n\nPress Esc to snap the camera back behind you.",
     "", "", "", ""},
    {"Getting around", "Sitting and touching",
     "Right-click an object to see what it can do: Sit Here, Touch, Open or Buy.\n\nMany chairs and poseballs sit you down with a left click too. Stand up from the button that appears at the bottom of the screen.",
     "", "", "", ""},
    {"Getting around", "The map",
     "The Map shows the whole world. Double-click a spot, or search for a region by name, to teleport there.\n\nGreen dots are other people.",
     "rail:map", "", "Open the map", "world_map"},
    {"Getting around", "Search",
     "Search finds places, events, people, groups and things for sale.\n\nNew here? Try searching for \"welcome area\", \"freebies\" or \"sandbox\".",
     "rail:search", "", "", ""},
    {"Getting around", "Going home",
     "Home takes you back to your home location.\n\nTo set it, stand on land you own (or where you are allowed) and choose World > Set Home to Here.",
     "rail:home", "", "", ""},
    {"Getting around", "Saving places",
     "The star saves the place you're standing in as a landmark, so you can come back later.\n\nRight-click the star to copy a link to this spot and share it.",
     "bar:favorite", "", "", ""},

    // Chat & friends
    {"Chat & friends", "Nearby chat",
     "Nearby chat is public: everyone within 20 metres can read it.\n\nClick the box at the bottom of this window, type, and press Enter. Ctrl+Enter shouts (100 m); Shift+Enter whispers (10 m).",
     "floater:aurexa_nearby", "aurexa_nearby", "", ""},
    {"Chat & friends", "Private messages",
     "Instant messages (IMs) are private and reach people anywhere in Second Life, even when they're offline.\n\nOpen someone's profile and choose IM. All your conversations gather in this window.",
     "floater:im_container", "im_container", "", ""},
    {"Chat & friends", "Your profile",
     "This is you. Set your status, edit your profile and choose what people see.\n\nClick anyone's name or avatar to see their profile too.",
     "bar:profile", "", "", ""},
    {"Chat & friends", "Making friends",
     "People shows your friends, residents nearby and your groups.\n\nTo add a friend, right-click their avatar (or open their profile) and choose Add Friend. They need to accept, then you can see when they're online.",
     "rail:people", "", "", ""},
    {"Chat & friends", "Groups",
     "Groups are clubs, communities and stores. Joining a store's group often unlocks gifts and news.\n\nYou can join a limited number of groups, so leave the ones you no longer use.",
     "rail:people", "", "", ""},
    {"Chat & friends", "Staying safe",
     "If someone bothers you, right-click their name and choose Block. You can also report abuse from the Help menu.\n\nNever share your password. Linden Lab will never ask for it.",
     "", "", "", ""},

    // Inventory
    {"Inventory", "Your inventory",
     "Everything you own lives in your Inventory: clothes, your body and head, landmarks, gestures and more.\n\nClick here to open it.",
     "rail:inventory", "", "", ""},
    {"Inventory", "Finding things",
     "Type in the search box to find an item by name. Recent shows new deliveries; Worn shows what you have on.\n\nStore folders usually carry the store's name, so search for that too.",
     "floater:inventory", "inventory", "", ""},
    {"Inventory", "Unpacking boxes",
     "Purchases often arrive in a box. Right-click it > Add, then click the box (or its HUD) to unpack. Accept the folder it gives you, then Detach the box.\n\nOr, where you're allowed to build, drag it onto the ground, right-click > Open > Copy to inventory.",
     "floater:inventory", "inventory", "", ""},
    {"Inventory", "Add or Wear?",
     "Right-click clothing or hair and choose Add to put it on with everything you already wear.\n\nWear can replace what's on the same spot, which can take off your mesh head or body. When in doubt, choose Add.",
     "floater:inventory", "inventory", "", ""},
    {"Inventory", "Taking things off",
     "Open the Worn tab, right-click one item and choose Detach (or Take Off for system layers).\n\nTake off one piece at a time: your body and head are attachments too.",
     "floater:inventory", "inventory", "", ""},
    {"Inventory", "Saving outfits",
     "When you love a look, save it as an outfit in Appearance. Outfits are links to your items, so keep the originals.\n\nWearing a saved outfit brings back the whole look in one click, a great safety net before you try new things.",
     "floater:appearance", "appearance", "", ""},

    // Your avatar
    {"Your avatar", "Mesh heads and bodies",
     "Most residents wear a mesh body and mesh head: detailed attachments that sit over the basic avatar.\n\nClothes are made to fit specific bodies, so the body you pick decides which clothes fit you.",
     "", "", "", ""},
    {"Your avatar", "Where to get them",
     "Popular bodies include Maitreya, Legacy, eBody and Belleza; popular heads come from LeLUTKA, Catwa and Genus. Most stores have free demos: try them before you buy.\n\nThe store directory lists heads, bodies, skins and hair, and the Second Life Marketplace has thousands more.",
     "", "", "Browse stores", "aurexa_stores"},
    {"Your avatar", "Putting them on",
     "Save your current outfit first. Then, from each product's folder, Add the body, the head and their HUDs (the on-screen controllers).\n\nWear the recommended shape if you like, and follow the creator's guide. Change one part at a time.",
     "floater:inventory", "inventory", "", ""},
    {"Your avatar", "Skins and Bakes on Mesh",
     "Bakes on Mesh (BoM) lets your mesh body and head show system skins, tattoos and clothing layers.\n\nSwitch BoM on in your body's and head's HUD, then wear a skin: it appears on your mesh by itself.",
     "", "", "", ""},
    {"Your avatar", "Moving BoM layers",
     "BoM layers stack like sheets of paper: skin at the bottom, then tattoos, then clothing layers.\n\nTo reorder them, open Appearance > Edit Outfit, select a tattoo or clothing layer and use its up and down arrows to move it above or below another layer.",
     "floater:appearance", "appearance", "", ""},
    {"Your avatar", "Alphas",
     "An alpha hides parts of your body so clothes don't poke through. Many bodies hide sections from their HUD instead.\n\nHide only what the outfit needs. If parts of you vanish, take the last alpha off.",
     "", "", "Open alpha tool", "aurexa_alpha"},
    {"Your avatar", "Adding things to your body",
     "Right-click jewelry, shoes or hair > Add. Rigged mesh fits by itself.\n\nUnrigged items may need moving: right-click the item on you > Edit, then drag the arrows. Use Attach To to choose a different spot on your body.",
     "", "", "", ""},
    {"Your avatar", "Your shape",
     "Your shape sets your height and proportions. Right-click yourself > Edit Shape to change the sliders.\n\nSave a copy before you start, and keep the shape that came with your head if it was made for it.",
     "", "", "", ""},

    // Aelo
    {"Aelo", "The top bar",
     "This bar shows where you are. Click the compass for the region, parcel and your favourite places.\n\nThe star next to it saves a landmark.",
     "bar:compass", "", "", ""},
    {"Aelo", "The left rail",
     "The rail holds Back, Home, Search, People, Inventory and Map. The menu at the bottom opens every Aelo tool.\n\nPrefer more room? Hide the rail from the Me menu.",
     "rail:menu", "", "", ""},
    {"Aelo", "Settings",
     "Press Ctrl+P for Settings. Every option is in one window with search, and Undo puts back anything you changed.",
     "", "", "Open Settings", "aelo_settings"},
    {"Aelo", "Themes and decorations",
     "Make Aelo yours! Pick a theme in Aelo Studio.\n\nThe Decoration Shop has premium themes, name tag decorations and profile stickers. Decorate your profile with the stickers you own.",
     "", "", "Open Aelo Studio", "aurexa_theme"},
    {"Aelo", "Photo Studio",
     "Take beautiful pictures in Photo Studio: lenses, depth of field that focuses on faces, poses and lighting.\n\nHide the interface and fly the camera with W A S D for the perfect angle.",
     "", "", "", ""},
    {"Aelo", "Weather and more",
     "Weather Studio adds rain, snow and puddles to your view. Ctrl+Alt+F finds objects nearby by name, and Ctrl+Alt+H makes the interface float like a hologram.",
     "", "", "Open Weather Studio", "aelo_weather"},
    {"Aelo", "You're ready!",
     "That's the tour! Come back any time from Help > Beginner tour.\n\nSay hi to people: most residents love helping newcomers. Have fun out there!",
     "", "", "", ""},
};
inline constexpr int count = int(sizeof(lessons) / sizeof(lessons[0]));

inline int clampStep(int step) { return step < 0 ? 0 : step >= count ? count - 1 : step; }
// The first lesson of a section, or -1.
inline int sectionStart(const char* section)
{
    for (int i = 0; i < count; ++i)
    {
        const char* a = lessons[i].section;
        const char* b = section;
        while (*a && *a == *b) { ++a; ++b; }
        if (!*a && !*b) return i;
    }
    return -1;
}
}
