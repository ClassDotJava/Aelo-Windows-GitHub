/** What's new in Aelo, shown on the login screen. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Built into the viewer so the page never depends on a web page loading.
 * Made from WHATS_NEW.md by tools/whats_new.py: edit that file, not this one. */
#pragma once
#include <string>
#include <vector>

namespace AeloWhatsNew
{
struct Release
{
    std::string date, title;
    std::vector<std::string> items;
};

inline const std::vector<Release>& releases()
{
    static const std::vector<Release> list{
        {"December 3, 2026", "Shapes, parties & fresh artwork",
         {"Decorate: the window no longer shrinks into a corner when a profile frame is on.",
          "Shape Mixer: borrow the head, body or chosen parts of another shape, blend each part, and save it as a new shape.",
          "Inventory: right-click a shape and choose Mix with my shape to open it in Shape Mixer.",
          "Owner studio redo: grouped side menu, a Needs you list, and one-click Approve or Decline for store requests.",
          "Store editor redo: one settings panel beside a big preview, and an Edit / Preview switch on phones.",
          "Creator terms now say original work only: no characters or brands you don't own.",
          "New: Aelo Together. Start a party, invite online friends, see everyone's heads and chat in one window.",
          "Aelo Together: follow the leader when they teleport, or turn on Always follow.",
          "Aelo Together: the leader can start a Watch Together room the whole party can join.",
          "Smart Camera: an optional over-the-shoulder camera that moves in for walls and ceilings, then eases back out.",
          "Smart Camera keeps its own view for walking, sitting and driving, and glides back after you look around with Alt.",
          "Turn Smart Camera on from the Me menu, where its settings are too. Swap shoulder with Ctrl+Alt+V.",
          "Name tag artwork now shows in full, like on its shop card: ornaments keep their shape and your name sits inside the frame.",
          "Long names stretch only the thin rim of a name tag, never its bows, paws or roses. Uploaded tag art is no longer cut at the corners.",
          "Decorated name tags now frame just your name and photo. Role, title and song sit above and below the frame.",
          "Edit Studio no longer blinks closed and reopens when you click another object while editing.",
          "Chat packs now show in the on-screen nearby chat too, not just the chat window.",
          "Profile decorations redrawn: 24 full-profile frames and 33 avatar borders, with animation that fits each design.",
          "Portrait borders follow the artwork's opening, keeping your picture inside the frame.",
          "New White Leopard collection: banner, avatar border, profile frame, card background, nametag, chat pack and animated effects.",
          "Six animated White Leopard stickers and a matching collection bundle complete the set.",
          "All 319 official shop thumbnails refreshed with matching framing, current theme artwork and readable animated text samples."}},
        {"December 2, 2026", "New banners and a smaller installer",
         {"Profile banners redrawn: sharper, cleaner artwork across the shop.",
          "Aelo now asks before it updates itself automatically. Change it any time in Settings, under Updates.",
          "Shop artwork downloads the first time you see it, so the installer is much smaller.",
          "Blender Live Preview: faster updates, rigged meshes, and Follow me so the preview walks with you.",
          "New music and media window.",
          "Removed the Hello Kitty, Kuromi and Chrome Hearts themes.",
          "Halo with a premium theme: each top bar gets its own frame instead of one strip across the screen.",
          "Outfits: the You, now picture waits for your whole outfit and never shows a T-pose.",
          "Try On: drag clothing folders onto the window, flip through each look, Love or Pass, then wear it or save it.",
          "Portals: teleports, even short hops, draw the world into a glowing portal that opens onto where you arrive."}},
        {"December 1, 2026", "Halo HUD and in-viewer updates",
         {"New Halo HUD layout. Orbit and Classic are still there in Customize.",
          "Avatar pictures are now taken with the real renderer, so they match how you look in-world.",
          "Aelo can now download and install updates from inside the viewer.",
          "Graphics looks set every value, and the lowest setting is now truly the fastest.",
          "Sunlight no longer shines through walls."}},
        {"November 29, 2026", "Smoother login and loading",
         {"What's new now opens right here, with a Back button and Esc to return.",
          "The wave on your account card is smoother, with eased motion and no snapping.",
          "A new loading flight: you glide forward, steady and upright, instead of paddling."}},
        {"November 28, 2026", "Chat redesign, chat bubbles and an inventory sorter",
         {"Your chats stay in a list on the left: All, People and Groups, pinned chats, unread counts.",
          "People shows friends online and people nearby; Groups shows all your groups. One click starts a chat.",
          "Ctrl+J jumps to any chat, friend, nearby person or group.",
          "Chat bubbles: people who message you float at the side of the screen. Click to open, drag to move.",
          "GIFs play smoothly and keep their shape; videos load without a white flash.",
          "Chat rows show name effects, decorated pictures, badges and group roles.",
          "Edit Studio: no more tools floating outside the window, much less lag, quick actions and Edit linked.",
          "Inventory sorter: files loose items into Sorted folders, with your own rules for tags and stores."}},
        {"November 28, 2026", "Photo mode, posing and shoe contact",
         {"Shared photo sessions carry everyone's poses.",
          "Pose tools: mirror, symmetric editing, hand poses, look at camera and rest on ground.",
          "Shoe contact rebuilt for heels, sneakers, platforms and bare mesh feet.",
          "Photo Studio pages redesigned as cards; one-tap face focus and autofocus."}},
        {"November 28, 2026", "A guided tour, a new loading screen and more",
         {"A beginner tour with Aelo points at the real controls and explains them (Ctrl+Alt+B).",
          "New loading screen, living login pictures and a new Materialize effect.",
          "New Settings window (Ctrl+P), look presets and better lighting.",
          "Weather with puddles, snow and haze; a new login screen with your saved accounts."}},
    };
    return list;
}
}
