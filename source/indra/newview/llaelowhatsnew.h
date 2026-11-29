/** What's new in Aelo, shown on the login screen. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Built into the viewer so the page never depends on a web page loading.
 * Newest first; keep each line short enough to read at a glance. */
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
