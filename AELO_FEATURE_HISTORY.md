# Aelo feature history

From the first Aurexa native alpha through the November 11, 2026 Orbit notification update. This is a history of documented additions and shipped-in-source changes. Some features were redesigned, renamed, or moved after their first release. The earliest notes combine several alpha versions, so their features are grouped where the original version is unclear. Prototype-only ideas are listed separately.

## Alpha 0.1–0.10.1 · Collection, AO, and the first workspace

- **0.1–0.2 · Collection inventory.** Added a native inventory workspace with item cards, thumbnails and placeholders, item details, search, filters, categories, tags, favorites, and explicit batch selection. Mesh objects could stay uncategorized until you applied a suggestion or assigned a category. Organizing these early views used local metadata. The original folder inventory remained available.
- **0.3 · Native animation overrider.** Named AO sets with standing, walking, running, flying, sitting, and other movement slots. Select animations from your inventory, choose stand cycling and its interval, toggle the AO from the toolbar, and keep it running with its window closed. It pauses in contexts such as teleporting or editing appearance.
- **0.4 · Floating interface.** Rounded glass controls and windows, floating toolbar buttons, hover lift, pressed and focus states, translucent tooltips, clearer HUD text, and a reduced-motion setting. Collection became resizable and reflowed its cards.
- **0.5 · Appearance and sorting.** Theme presets and custom accent colors, a redesigned top bar, and separate sort choices and direction for Recent, Name, and Category.
- **0.6 · Creator folders.** Browse physical folders and subfolders, see links in their folders, and set folder-level category labels for eligible items. Added folder breadcrumbs and shortcuts back to Classic Inventory.
- **0.7 · Nearby Chat and speech.** Floating lower-left message cards and above-avatar speech bubbles with separate name labels, readable styling, and adjustable presentation.
- **0.8–0.8.1 · Glass, AO, and inventory polish.** Glass opacity controls, faster Collection refresh, randomize an animation per movement, and random stand cycling. The main AO button opens setup and Shift-click toggles it. Navigation, top-bar controls, and chat/name-tag readability were refined.
- **0.8.2 · Glass login.** Centered member login card, original backdrop, readable account fields and focus states, expandable grid/location settings, and on-demand Second Life news.
- **0.9 · Floating docks.** Larger icons, mouse-over magnification, timed auto-hide, edge reveal, configurable size and delay, and drag/reorder support.
- **0.10–0.10.1 · In-world workspace.** Grouped social/travel, personal, and camera/creator tools across the docks. Added original icon artwork, colored and glass icon finishes, HUD accent tinting, and message-alert refinements.

[Early development notes](DEVELOPMENT.md) · [Folder browsing](FOLDERS_START_HERE.txt) · [Animation overrider](AO_START_HERE.txt) · [Floating docks](FLOATING_DOCKS_0_9.txt)

## Alpha 0.11–0.24 · Everyday tools, graphics, and themes

- **0.11 · Everyday workspace.** Home shortcuts, compact Nearby Chat, Sky & lighting, separate name and speech cards, grid/list inventory views, folder creation and drag/drop, and outfit actions through the native appearance controls.
- **0.12–0.13 · Collection overhaul.** Rebuilt folder and category browsing, separate Preview and Organize views, readable panels at smaller sizes, and a rotatable, zoomable native mesh preview for already-worn objects. Improved overhead text visibility while zooming.
- **0.14 · Dashboard.** Charcoal and mint theme, labeled navigation rail, unified header, and a Home workspace showing real region and balance alongside inventory, outfits, AO, conversations, people, map, and environment shortcuts.
- **0.15 · Cinematic Graphics.** Cinematic, Clean, and Warm looks. Everyday, High, and Photo quality presets. Exposure, saturation, contrast, sharpening, depth of field, and restoration of previous graphics settings.
- **0.16–0.17 · Hello Kitty and Y2K.** Distinct shapes, panels, toggles, and tool icons. Added independent interface, dock button, and icon-art sizing, dock hiding across themes, and corrected duplicate teleport popups after accepting or declining.
- **0.18 · Overhead text repair.** Aligned text and outline depth so distant avatar labels and speech stay readable.
- **0.19 · Full Collection auto-sort and Kuromi.** Sort across loaded inventory, suggest categories and creator folders, review unclear matches, cancel, and undo. Added midnight/lavender Kuromi controls and docks.
- **0.20 · Camera roll and Windlights.** Roll arrows, an angle slider, horizon leveling, and camera reset. Browse and switch bundled, local, or inventory sky, water, and day-cycle presets, with an option to return to shared lighting.
- **0.21 · Animated login and experimental RLV.** Dark animated login, Aurexa branding and splash, and opt-in restrictions for standing, flying, teleporting, and nearby chat, with a clear-and-disable control. This release covered an RLV subset.
- **0.22–0.24 · White Matte, Gothic Silver, and audio.** Added White Matte and Chrome Hearts-inspired themes, original looping login ambience, volume and mute controls, a soft-pop click, custom UI sounds by tool group, and consistent feedback across menus, sliders, lists, and buttons.

[Historical release notes](START_HERE.txt) · [Cinematic Graphics](CINEMATIC_GRAPHICS_0_15.txt) · [Camera and Windlights](CAMERA_AND_WINDLIGHTS_0_20.txt) · [GUI click sounds](GUI_CLICK_SOUNDS_0_24.txt)

## Alpha 0.25–0.44 · Distribution, creator tools, and visual polish

- **0.25–0.29 · Installer and beginner help.** Windows installer builder with matching source and checksums, validation for packaged artwork/fonts, an artwork repair utility, and an optional eight-lesson guide with saved progress and explanatory hover tips. Corrected UI spacing and focus outlines.
- **0.30–0.32 · Life, Desktop, macOS, and radial tools.** Sims-inspired Life and macOS-inspired Desktop themes with their own Home layouts and tool arrangements. Added a native Mac build kit, a radial tool layout, and an Add / Remove / Reorder tool picker.
- **0.33–0.34 · Camera Motion and Sparkles.** Smooth pan/orbit/zoom, avatar bone and object tracking, screen-space highlight sparkles, and a diamond glint mode with size, strength, threshold, and color-fire controls.
- **0.35 · Creator Workspace.** Building, outfits, and photography layout presets, named layouts, restore previous, align and evenly space selected objects, photo guides, camera bookmarks, inventory packaging review, permission audits, batch rename, creator collections, selected-object performance statistics, and Product Workbench.
- **0.36–0.40 · Theme and login overhaul.** Custom login background selection, Lo-fi Cafe and its illustrated login, guided creator task cards, distinct login illustrations and responsive login cards across the included themes, plus redesigned in-world windows, menus, controls, tabs, and typography.
- **0.41 · Native Inventory Workspace.** Quick system-folder shortcuts, normal folder tree and single-folder views, Recent/Wearing/Favorites, search by name/creator/description/UUID, and native drag/drop, multi-select, previews, Marketplace access, and item actions.
- **0.42–0.44 · Login, Windows 11, and UI repair.** Login header fixes, Windows 11-inspired mica-style theme with an original login backdrop, theme-specific click sounds, and inventory/UI fixes.

[Installer](DISTRIBUTE_AUREXA_0_25.txt) · [Creator Workspace](CREATOR_WORKSPACE_0_35.txt) · [Guided creator tools](CREATOR_GUIDE_0_38.txt) · [Inventory Workspace](INVENTORY_WORKSPACE_0_41.txt)

## Alpha 0.45–0.65 · Shop, profiles, Pose Studio, and Blender

- **0.45–0.46 · Decoration Shop, Pink Pupcore, and Cutecore.** The first shop catalog offered animated banners and portrait borders. Both cute themes got their own controls, icon artwork, docks, login, Home layout, and sounds, followed by more distinct satin, charm, pearl, bow, and lace treatments.
- **0.47 · Voice indicator.** Theme-colored vector microphone marks and voice waves, idle and speaking states, contrast outlines, and reduced-motion handling. Kuromi and Chrome received their own marks in 0.49.
- **0.48 · Resizable tool windows and Product Packer.** Window-edge and corner resizing, selection review and destination checks for packing inventory, and a copyable starter unpacker script.
- **0.49 · Chrome overhaul.** Silver Atelier Home, black enamel, metallic semantic icons, silver bevels, engraved corners, and a refreshed Chrome Hearts-inspired login and shared UI.
- **0.50 · Vendor Shop.** Private in-world account connection, catalog cards and animated previews, Featured/Browse/Owned/Favorites, search, sort and pages, product details, Visit vendor, and Equip.
- **0.51–0.53 · Profile card and beginner tour.** New profile header with banner, portrait, identity, bio, groups, editing, privacy, and decoration controls. Added an opt-in first-run tour and improved the profile fallback cover, sizing, and layout.
- **0.54–0.58 · Jewelry lighting.** Registered gem-material lighting, diagnostics, automatic legacy reflection/specular handling, low-environment specular recovery, and colored facet glints.
- **0.59–0.60 · Local Pose Studio.** Pose loaded avatars locally, select bones by category or search, use joint dots and a live skeleton preview, adjust rotation/position, mirror supported changes, undo/reset, save named poses, import/export, and retarget saved poses. Later releases extended joints, attachment updates, and camera/pose integration.
- **0.61 · Blender Live Preview.** Local static mesh preview in the viewer using Blender-selected objects, supported modifiers, UVs, base color and textures. Includes auto-update, placement, scale/rotation, pause, and clear. Also improved lazy inventory loading and Received Items.
- **0.62 · Received Items and in-viewer Shop checkout.** Direct access to the native inbox, delayed-load retries, current shop quotes, native pay confirmation, vendor receipt tracking, ownership refresh, and more decoration styles.
- **0.63 · Animated profile collections.** Separate banner, portrait border, card background, and full-card frame slots. Added Velvet Cathedral, Lunar Moth, Crimson Reverie, Sakura Shrine, Kitsune Twilight, Wisteria Dream, Rainy Day Records, and Midnight Matcha, plus new pieces for existing collections.
- **0.64 · Website uploads and animated name tags.** Owner upload of PNG/GIF art as drafts, previews and publishing, atlas-based animation, and an overhead name-tag slot with matching collection designs.
- **0.65 · Shop previews and Mac distribution workflow.** Enhanced shop previews, Mac repository preparation, GitHub Actions Mac build workflow, and a DMG/source/checksum export. The associated 0.65.x releases repaired Mac toolbar and Blender build integration.

[Decoration Shop](SHOP_AND_CUTE_THEMES_0_45.txt) · [Pose Studio](POSE_STUDIO_0_59.txt) · [Blender preview](LIVE_PREVIEW_AND_INVENTORY_0_61.txt) · [Profile collections](PROFILE_COLLECTIONS_0_63.txt) · [Mac build workflow](MAC_DEPLOYMENT_GUIDE_0_65.md)

## Alpha 0.66–0.82 · Social features, premium identities, and the Aelo rebrand

- **0.66 · Conversations and Glass.** Resizable Nearby conversation cards with arrival animation, independent motion for overhead speech, updated glass controls, favorite people, quick message/profile actions, and friend/favorite name colors.
- **0.67–0.67.1 · Experience Studio.** Seven color LUTs, levels, gamma, vibrance, fade, vignette, grain, chromatic fringe, bloom, saved looks, before/after and restore. Added parcel music Manual/Ask/Automatic and persistent Stop, shopping focus, chat font and size controls, optional chat packs, automatic shoe contact, pinned conversations, per-person color overrides, search/latest/emoji in chat, and expanded Nearby, IM, and group message bubbles.
- **0.67–0.74 · Eight premium identities.** Crimson Court, Gothic Eclipse, Lofi Afterhours, Sakura Daydream, Velvet Senpai, Static Hearts, Seaside Reverie, and Mecha Pulse. Across these releases they gained matching bundles/chat packs, distinct native shapes and materials, original illustrations and login scenes, dock motion, theme clicks, and shop/Studio previews.
- **0.68–0.69 · Shop and chat studio.** Owner gifts/grants to a selected resident, grant-all, ownership checks, audit records, customer gifting of an eligible owned item, chat-pack previews and equip, and readability controls.
- **0.70–0.70.1 · Launch and Studio.** Animated native Windows/Mac splash, consistent login cards and new premium backdrops, Included and Purchased theme galleries, and posed attachment update fixes.
- **0.71 · Continuous motion and alpha access.** Idle motion on premium buttons and dock borders, scale-friendly profile borders/frames, reduced-motion freeze, and optional owner-controlled alpha test keys.
- **0.72 · Everyday, creator, and Blender tools.** Local parcel isolation and region-arrival alerts, multi-select group chat and teleport offers, eye/neck/ankle adjustments, one-shot ground snap, a decoration placement grid with Shift bypass, return selected objects, local live Blender bone streaming, owner catalog/batch editing, and event calendars with reminders.
- **0.74.2–0.75 · Separate tools and private schedules.** Kept Events and Creator tools in distinct windows. Added a searchable Creator Workspace card gallery with filters/favorites and private per-avatar event schedules, shopper/seller roles, locations and deadlines. Refined chat motion, inventory loading, and shoe geometry detection.
- **0.76–0.79 · Text decorations.** Animated letter ink evolved into separately equipped, per-person effects. Vampire, Moonlight, Lofi, Sakura, Anime, Grunge, Water, and Mecha add distinct glints, petals, scan bands, motes, or ripples. Reduced motion freezes letter effects and suppresses the radiating accents.
- **0.78 · Catalog deletion and uploaded borders.** Owner preview/confirmation for removing a product everywhere in the shop, including dependent entitlements, while preserving transaction history. Repaired uploaded animated border atlas rendering.
- **0.79 · Aelo Viewer rebrand.** Updated visible viewer, login, shop, tools, splash, and installer naming. The existing A logo and compatible internal IDs carried forward.
- **0.80 · Flycam, Spotify, and badges.** Free camera with independent avatar movement, speed and glide, and keyboard/look controls. Added opt-in Spotify desktop song/artist display and official Owner, Manager, and Alpha Tester labels. Repaired theme texture IDs.
- **0.81 · Photo Studio and identity.** Saved scenes and viewpoints, camera paths with timing and easing, playback and object tracking, focal length/roll/focus, composition guides, countdown PNGs, initial depth cutout, and scene XML import/export. Added controller setup, legacy-sky grading, optional role badge display, custom badge design, and invite-based staff accounts with Owner/Manager/Moderator access.
- **0.82 · Build maintenance.** Source verification and upgrade compatibility repairs for 0.81 variants.

[Experience Studio](UPDATE_0_67.txt) · [Everyday and creator tools](UPDATE_0_72.txt) · [Premium themes](UPDATE_0_74.txt) · [Aelo rebrand](UPDATE_0_79.txt) · [Photo Studio and identity](AELO_0_81_START_HERE.md)

## Alpha 0.83 · Themes, profiles, camera, and creation

- **Themes and artwork.** Modern filled controls, Dark Matte outline controls, Modern Light, updated Kitty/Kuromi/Lo-fi artwork, illustrated Cozy Breeze and Dreem, Moonveil’s monochrome lunar design, and Contact Sheet’s film-inspired design and animated stickers. Added shared theme palettes, distinct silhouettes and button families, per-theme artwork/compass treatment, animated login scenes and original audio, with reduced-motion and low-power options.
- **Profile and identity.** Independent decorations and chat packs, sharper theme artwork and name-tag fixes, custom role badges and verification, profile sticker editor with search, filters, favorites, recents, live preview, drag/group select, position/scale/rotation, flips/layers, copy/paste, and undo/redo. Separate voice-indicator size controls for yourself and others, muted marker, and a live sample.
- **Onboarding.** A replayable welcome, free theme selection, optional Shop and RP setup, saved progress, and a progressive feature tour.
- **Camera and snapshots.** Snapshot opens a full Camera Mode with lens, focus, roll, guides, lighting, effects, pose, scenes, and export. Added subject-based transparent PNG capture, selectable people/object linksets and attachments, checkerboard preview, black preview background and fringe fixes, aspect presets, custom sizes up to 4096 per side, countdown and clean export. Saved viewpoints can include a local pose. Added responsive nearby avatar zoom, instant sky/water/day-cycle switching, and camera restore integration.
- **Poser and avatar.** Expanded local joint editing and projected gizmo work, capture/restore of camera state around posing, and improvements to rigged shoe contact, dense meshes, PBR shoes, and one-shot foot snap.
- **Creator tools.** Shape XML import creates a new wearable shape with a separate Wear action. Bulk Mesh adds file/folder drop, background scanning, model wireframes, per-model native LOD/physics/fee review, a queue, pause/cancel/retry, results and JSON report.
- **Cinematic Graphics.** Shadow Softness and a Photo preset with higher-resolution shadows and SMAA where supported. Locked exposure and unused grading/sparkle effects skip unnecessary render work.

[Theme update](THEME_UPDATE_0_83.md) · [Moonveil and Snapshot](MOONVEIL_AND_SNAPSHOT_0_83.md) · [Camera and Bulk Mesh](CAMERA_PHOTO_AND_BULK_MESH_0_83.md) · [Redesign](VIEWER_REDESIGN_IMPLEMENTATION_0_83.md)

## Alpha 0.83 · Roleplay, inventory, and social

- **Roleplay mode.** Opt-in needs simulation, theme-aware configurable HUD, local health history, active drains, pause and AFK handling, home object assignments, Closet wardrobe rules, and separate interaction-speed controls. Zones support boxes/polygons, snap, object anchors, presence/sit/click activation, edits and undo/redo.
- **Roleplay food and rooms.** Bed rest with progress and recovery, starter rooms and portable layout templates, optional backup, searchable Food & Drink library, learn worn or selected food, drag-drop/quick labeling, recipe import/export, serving spots, cooldowns and use limits, shared food publish/refill, and owner choices for empty objects. Party invitations, consent-based needs sharing, and shared servings connect through Watch Together.
- **Wardrobe & Vault.** Folder tree, searchable cards and previews, smart views, private tags, Inbox group review, Smart Tidy, saved sorting rules, preview and confirmation before moves, reviewed batch sorting, cleanup suggestions, and batch undo. Preferences add per-type double-click actions, Shift to swap Wear/Add, Alt for preview where available, landmark confirmation, and warnings for large/no-copy selections. Classic Inventory remains available.
- **Conversations.** Chats/Friends/Groups sidebar, find a resident and start an IM, teleport offers without a friendship requirement, compact and floating/docked chat, adjustable opacity, and Quick Chat when the full Nearby window is closed. Chat and inventory have independent window scaling.
- **Activity and Spotify.** Activity Card on profiles, local status editing and presentation controls, audience-controlled sharing, viewer activity and Watch indicators, plus Spotify connection and privacy controls. Linked Spotify sharing depends on service configuration and consent.
- **Watch Together.** Separate room service, in-viewer YouTube/Twitch/direct-media playback, synchronized play/pause/seek where supported, queues, suggestions and votes, invitations, chat, host/moderator controls, room locking and reconnect. Added docked, floating, mini, and fullscreen layouts, theme integration, display names, reactions, and improved seek handling.

[Roleplay and stickers](ROLEPLAY_AND_STICKERS_0_83.md) · [Roleplay overhaul](design/roleplay-overhaul/RELEASE.md) · [Conversations and quick view](SHAPES_CHAT_AND_QUICK_VIEW_0_83.md) · [Watch Together](WATCH_TOGETHER_0_83.md)

## Alpha 0.83 · Decoration Shop and owner tools

- **Creator marketplace.** Creator storefronts and permissions, independent rates for listing/upload fees and commission, draft and review queues, artwork preview and animation processing, and storefront light/dark mode.
- **Customer experience.** Direct account connection/recovery, updated storefront and performance settings, private purchase/receipt history, pending orders, downloadable receipts, and continued support for existing ownership and equip slots.
- **Owner Studio.** Staff-scoped search and review, audit reasons, owner grants, listing decisions, and commission/payout reporting.
- **Hosted shop operations.** A hosted receiving avatar, authenticated receipts, private payout terminal, order/payout recovery, bot status and reconnect controls, teleport and named login destinations, terminal relocation, and a separately documented owner-only website wallet for the hosted shop account.

[Creator marketplace](CREATOR_MARKETPLACE_0_83.md) · [Shop terminal](SHOP_TERMINAL_0_83.md) · [Bot management](BOT_MANAGEMENT_0_83.md) · [Hosted shop wallet](BOT_WALLET_0_83.md)

## Alpha 0.83 · Orbit HUD and the latest notification update

- **Orbit layout.** Live Classic/Orbit switching, HUD rails, bottom action bar, compass, status gauges, command wheel, Fast Travel, All tools, independent per-account HUD profiles, and Classic menu access. Custom tool placement, reorder, overflow, undo/redo, reset, and per-dock/per-button sizing.
- **HUD polish.** Theme-specific button families and compass artwork, sharper device-pixel borders and vector glyphs, pointing-hand hover on enabled dock buttons, improved press/release/focus states, Subtle/Normal/Playful click feedback, tooltips above the action bar, long parcel-name scrolling, and clearer large-balance display. Scripted object dialogs fit near the object within screen bounds.
- **Notification Center.** Themed newest-first popup lane beside the gauges. A default of three visible popups, a one-to-six setting, overflow control, compact presentation, an integrated 99+ badge, and categories for IMs, groups, friends, system, Shop, Watch Together, and teleports. Per-category Popup/Popup and sound/Tray only/Off choices, mark-as-read, five-minute snooze, resume, Do Not Disturb, and notification history. Popups respect active drawers, Photo Mode, and mouselook.
- **Adaptive HUD and diagnostics.** Optional night lighting adjustment, fewer decorative effects at sustained low FPS, less redundant layout work, and an Orbit CPU timing overlay with Ctrl+Alt+Shift+F10.
- **Build workflow.** Guarded incremental source updates, Windows build and installer commands, and updated Mac build/source export checks.

The Orbit wallet’s proposed Send L$ shortcut, Money tab, and custom receipt tracking were removed at your request. Existing payment notices appear as ordinary notifications. The separate owner website wallet was an earlier Shop feature.

[Orbit controls](ORBIT_QA.md) · [HUD implementation](HUD_REPLACEMENT_AUDIT.md) · [Customization](HUD_CUSTOMIZATION_AUDIT.md) · [Notification Center](design/orbit-notifications-083.md) · [Incremental builds](INCREMENTAL_BUILDS_0_83.md)

## Design work outside this history

Design notes also cover in-world Watch projection, further camera/poser improvements, and whole-viewer caching and list virtualization. Those design notes alone do not establish that a feature was shipped. The archive records source changes, and platform builds, live services, and in-world behavior have their own validation status.

