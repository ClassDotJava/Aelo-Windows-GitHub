# Aelo Viewer changelog

## 2026-11-28 - Chat redesign, chat bubbles, inventory sorter and Edit Studio fixes

- Chat list always on the left of the conversations window: All / People /
  Groups tabs, a search field, Pinned and Recent sections, profile pictures with
  borders, name effects and badges, the last message, the time and a red unread
  count. Right-click to pin a chat to the top (saved per account). People also
  lists friends online and people nearby, Groups lists every group you are in;
  one click starts a chat. Setting: AeloChatRail.
- Jump to a chat (Ctrl+J, or Jump to a chat... under Conversations in the menu): type a few
  letters to reach any open chat, friend, person nearby or group. Up and Down
  choose, Enter opens, Esc closes.
- Chat bubbles: people who message you float at the side of the screen with
  their picture, an unread count and a preview of the message. Click to open
  the chat, drag the stack to either side, hover for a dismiss button,
  right-click for Dismiss all or Turn off. They spring in from the edge, squish
  when pressed, glide when the stack reorders and pop away when opened. More
  than six fold into "+N". Setting: AeloChatHeads.
- The upper-right message pop-up is hidden while chat bubbles are on (the
  bubble shows the message). Right-click a bubble to bring it back. Setting:
  AeloChatHeadsHideToasts.
- Chat rows: the badge no longer covers the time, names show their name
  effect, profile pictures show the equipped border, and group chats show the
  sender's group title or Moderator after the time.
- GIFs in chat: smooth playback (every frame is ready before it moves, no
  stutter on the first loop), the picture glides to its real shape instead of
  jumping, a soft loading shimmer, no reload or fade when scrolling back, they
  keep their place when the viewer loses focus, and up to 8 play at once.
- Videos in chat: load under a dark cover with a spinner (no white flash),
  a round play button, keep playing when you click out of the viewer, and no
  longer restart when you scroll past them.
- Fixed: the chat list folding and springing back when switching chats, and the
  duplicate Conversations button over the messages.
- Edit Studio:
  - Fixed tools floating outside the window: hidden stock controls are now kept
    in a hidden holder instead of 300 to 1000 pixels to the left.
  - Much less lag while editing: no repeated searches of the texture panel
    every frame; the toolbar refreshes 10 times a second and the property
    pages reflow at most every 0.12 s while you drag.
  - Cleaner header: Find, Undo, Redo and More (Classic Edit, highlights, tool
    layout, every command).
  - Quick actions: Duplicate (Ctrl+D), Delete (Delete key), Take copy, Look at,
    Deselect.
  - Edit linked button beside Snap, Stretch, Scope and Highlights.
- Inventory sorter (Sort button in the inventory, or Sort inventory in the tools list):
  files loose things from the top of your inventory and Received Items into a
  Sorted folder (Avatar, Clothing, Shoes, Hair, Accessories, Animations & poses,
  Home & furniture, Boxes to unpack, Demos and more). Store folders move whole;
  nothing inside your own folders is touched. Review first, Undo the last sort.
  - Recognises shoes, hair and outfits from the folder name, the names of the
    items inside (a folder of tops, skirts and boots is an outfit) and well
    known store names.
  - Your own rules: words or tags like "doux, stealthic" or "[AV]" send matches
    to a folder you name, wherever it is in your inventory. "+ Rule" on any item
    it is unsure of fills one in for you.
  - Unsure items are left unticked and never filed automatically.
  - Optional: file new deliveries automatically (only sure ones; things you
    make yourself stay put).
  - Redesigned window: counts, destination chips that filter the list,
    coloured destination tags and the reason for each.
- Wardrobe & Vault is archived for now; Classic Inventory is the only
  inventory, and the duplicate Classic Inventory menu entry is gone.
- Validation: chat bubble, spring and wiring tests, chat effect tests, redesign
  window tests, inventory sorter tests (shoes, hair brands, outfits, rules) and
  Edit Studio tests. No viewer was built or launched by these checks.

## 2026-11-28 - Photo mode: shared posing, new pose tools and shoe contact

- Shared photo sessions now carry real poses. Every member (not only the host)
  can share the pose they build in Pose Studio, and everyone sees everyone's
  pose on their avatar. New session toggles: Share my pose, See everyone's
  poses. Only turned or moved joints are sent, when they change, at most once a
  second; leaving puts avatars back. Needs the updated Decoration-Shop server
  (`photo_sessions.py`: members-only `pose` action with strict validation and a
  16 KB cap) to be deployed.
- New pose tools in Pose Studio and the studio Pose page: mirror the whole
  pose, symmetric editing (changes mirror to the other side live), hand poses
  (relaxed, open, soft grip, fist, point, peace) for either or both hands, look
  at camera (up to 75 degrees), rest on ground, and keep the pose on the ground.
- Shoe contact sole detection rebuilt:
  - Bare feet on mesh bodies are measured from foot-weighted vertices instead
    of the whole body being rejected as too tall.
  - Stiletto tips and thin outsoles count: the sole is the lowest height that
    at least three vertices share within 8 mm; a lone stray vertex is ignored.
  - Every face is sampled at least 48 times, or completely; shoes and feet get
    three times the budget of loose objects. Rigged hair and tops are skipped.
  - Grounds on one foot when the other is hidden or over an unreadable floor,
    uses the planted foot when one is lifted, and allows steps up to 45 cm.
  - While posing, the pose itself is kept on the floor (kneeling, floor sitting,
    one-leg poses) instead of shoe contact freezing.
- Redesigned Shoe contact window: live side view of the shoe over the floor
  with the height in use, Live/Holding/Off badge, Off/Automatic/Snap once.
- Validation: new shoe-shape test (stiletto, sneaker with stray vertex,
  platform, low-poly boot, bare mesh-body feet, per-face sampling), original
  contact tests, Photo Studio tests and session-server tests (8, including
  pose sharing). No viewer was built or launched.

## 2026-11-28 - Photo Studio pages redesigned

- Lens & focus, Pose, Frame, Light, Looks, Scenes, Subjects and the Graphics
  drawer are now native cards: sliders with live values, switches, hold-to-repeat
  steppers, chip choices and colour tiles. One-tap lens chips (18 to 135 mm),
  lighting and look tiles, hold-to-move orbit buttons.
- Every control drives the original setting behind it, so behaviour and restore
  on exit are unchanged. Text fields, the subject list and the photo preview stay
  real fields inside the cards. Classic Photo Mode looks as before.

## 2026-11-28 - Picture mode redesign

- Camera chrome rebuilt as floating smoked glass over the viewfinder: round
  exit and a title capsule with live mode, frame, size and lens chips; Keep view
  and Classic; a rail of round tool keys (a strip under the bar on small
  windows); a capture dock with gallery, white-ring shutter and quick timer,
  frame, size and grid keys; mode carousel and lens chips.
- One-tap face focus key: locks depth of field on the face nearest the centre;
  tap again for the next face, then back to auto.
- Autofocus: with nothing locked, depth of field follows your chosen subjects,
  else a face near the pointer, else whatever is under it. Ignores the pointer
  over studio controls. Setting: Studio auto focus.
- With the interface hidden (studio clean view or the viewer's hide-UI), the
  flycam keeps working: W A S D, R/F, Q/E, mouse look and zoom.
- Fixed tool pages being darkened by the studio's glass layer.

## 2026-11-28 - Beginner tour with Aelo

- New spotlight tour: the screen dims except the real control being explained,
  and Aelo (the logo with eyes, white on dark themes, black on light) hops beside
  it with a speech bubble. 36 lessons in six sections: getting around, chat and
  friends, inventory, your avatar (mesh bodies and heads, where to get them,
  BoM layers and moving them, alphas, attachments, shape) and Aelo features.
- Starts on a new account's first login; anyone can open it with Ctrl+Alt+B or
  Help > Beginner tour with Aelo. Progress is saved per account. It only points,
  explains and opens windows.
- Fixed the spotlight sticking at full screen.

## 2026-11-28 - Loading screen, living login pictures and Materialize

- New loading scene: you fly toward a bright horizon through streaming stars,
  with where you are going, a progress line with steps (Connecting, Your world,
  Your look, Arriving), the message of the day and a rotating tip. Teleports use
  it too. Setting: Loading scene.
- Living login pictures: the featured account card breathes and waves hello.
  Idle, wave and flight frames are recorded locally with the login picture.
  Setting: Living pictures. Walk and flight animations for the rig.
- Materialize redesigned as a hologram on a light pad: progress arc, scanlines,
  edge glow, a scan ring at the load height, rising motes and a soft upward
  dissolve on arrival.

## 2026-11-28 - Holographic interface

- Optional (Ctrl+Alt+H, Me menu or Settings): the interface leans up to 3
  degrees toward the pointer, turning around it so clicks land where they always
  did, with a rim light, faint scanlines and slight colour fringing. Flat while
  typing or dragging; off with Reduce Motion.

## 2026-11-28 - Settings, graphics and lighting

- New Settings window (Ctrl+P): every option from the classic preferences in
  one searchable place, with Undo, native colour, notification, upload and
  click-action editors, and the key binding, controller and voice panels hosted
  inside. Classic preferences stay available.
- Look presets (Natural, Cinematic, Golden hour, Moody, Performance), AgX tone
  curve, eye adaptation, clarity, stronger and wider ambient occlusion, and
  smoother shadow edges.

## 2026-11-28 - Weather, login, groups and everyday fixes

- Weather: puddles that reflect, footstep ripples and splashes, snow that
  builds up, real haze, rain that falls in the world rather than on the screen,
  and a redesigned Weather Studio with an exit button.
- Weather looks right on avatars too, and the Weather Studio sliders no longer
  drag the window. Weather can be turned on from the studio again.
- New login screen: saved accounts as cards with a picture of your last look
  (kept only on this computer), one-click switching, start location, theme
  preview, and a cleaner sign-in. Fixed the grey logoff picture and the menu
  bar showing on the login screen.
- Modern group window with working buttons, and group insignia in People.
- Area search (Ctrl+Alt+F); copy a location link from the top bar (right-click
  the star or the compass); hide the left rail from the Me menu or Settings.
- Script permission requests (for example animation requests) always pop up.
- Minimized windows no longer leave their buttons floating on screen.

## 2026-11-27 - Rig Preview: import that works

- Rebuilt model import: .dae, .gltf and .glb are read with the same loaders
  Upload Model uses, so the preview shows exactly what an upload would; rigged
  models pose on your skeleton. .obj files (geometry only) can be pinned to a
  bone. Imported models no longer face the wrong way.
- Fixed a crash while importing.

## 2026-11-27 - Premium themes with artwork that moves

- Premium theme artwork now animates by material: water ripples, plants sway,
  flames flicker, mist drifts, ribbons flow and screens glow, driven by a motion
  map painted for each theme. Labels and click targets stay still; Reduce Motion
  turns it off.
- Fixed Kitty Hotline not moving, a glitchy smoke effect on Sakura Daydream,
  Sample Room and Glass House, and Sample Room's missing animation.

## 2026-11-27 - Premium top-bar corner fitting

- Removed the extra full-width rounded panel that protruded through painted
  header corners, and the location backplate that could create a stepped edge.
- Preserved complete header caps, aligned their reading band with the controls,
  and reserved viewport clearance for outside decoration tips.
- Fitted the calm center inside the artwork for all 23 premium themes.
- Validation: 138 source-art coverage cases across normal/wide layouts and
  100/150% scale, 43 regression tests and a native SDK syntax-only check.
  No viewer was built, prepared, installed or launched.

## 2026-11-27 - Fresh premium artwork for the redesigned GUI

- Replaced the native control artwork for all 23 premium themes with fresh
  generated assets, keeping each theme's identity and existing ownership.
- Added a separate illustrated rim surrounding the outside edges of the full
  top bar for every premium theme, keeping the bar's interior clear and readable.
- Fitted the artwork to the redesign's rounded buttons, icon keys, fields,
  window controls and shared Profile, People and Roleplay presenters.
- Preserved complete small bezels and window crests instead of slicing their
  ornaments. Repeated connector material keeps long trims in proportion.
- Connected the new dock pieces and tightened the action bar around its keys;
  end artwork no longer adds a second stretch of empty space beside the buttons.
- Retained theme-specific material animation, stable labels/hit targets and
  reduced motion. Original compasses and generated cursors remain available.
- Validation: native paint/optical-resizer fixtures, all-theme motion and
  regression checks, source-art browser review and SDK syntax-only checks.
  No viewer was built, prepared, installed or launched; in-viewer visual and
  performance verification follows the user's build.

## 2026-11-23 - Photo Studio: instant shutter, auto-save and gallery

- The shutter no longer re-renders the scene for screen-size photos. It copies
  the finished world frame (before HUD and interface) through a pixel buffer
  and fence, then scales, builds previews and saves on a worker thread. Larger
  sizes and Transparent mode still render at full size and show a notice.
- One tap per photo: shots save automatically to Pictures/Aelo (PNG or JPEG,
  never overwriting), with a flash, the local snapshot sound (respects Quiet
  snapshots) and a last-photo thumbnail. Studio stays live for the next shot.
- Cleaner layout: slim top bar, vertical tool rail, one capture deck with modes,
  lenses, Full screen/1:1/4:5/3:4/3:2/16:9 frames and Screen/HD/2K/4K/8K sizes,
  fading status pill and a large timer countdown.
- New gallery with this session's filmstrip, Open folder, Save a copy, Change
  folder, format and "show each photo after taking it". Esc returns to camera.
- Validation: capture-plan, layout (60–150% scale, 320 px–4K), resource and
  hook-order tests; the readback/develop path ran against SDK stand-ins. No
  viewer was built or launched; native timing and visuals await the user build.

## 2026-11-23 - Inventory search and cleaner animated text

- Removed unnecessary creator-name lookups from item-name and empty searches,
  reducing repeated metadata work for large inventories.
- Unified list and thumbnail search matching: case-insensitive names, trimmed
  input, spaced `+` terms and quoted whole phrases. Changing an exact phrase
  correctly restarts filtering. Existing inventory restrictions stay native.
- Gave visible searches a bounded, shared foreground allowance in Flow so
  background asset work cannot reduce them to its tiny idle allowance.
- Added native fetch startup/resume checks and clearer search scope/loading
  status. Search results are marked incomplete while inventory is loading.
- Restored steady text-effect letters with animated fill and subtle accents.
  Removed bobbing, thick outlines and synthetic shadows from effect letters;
  light/dark ink contrast adapts without changing the effect's pattern or clock.
- Kept continuous UI animation, reduced-motion support and native handling of
  links, selection and emoji. This replaces the earlier glyph-motion styling.
- Validation: 120,000-row source fixture, actual glyph emission across all 17
  effects, Flow regression policies and SDK syntax checks. Native account search
  timings and visual review remain for the user's build; no viewer was built.

## 2026-11-23 - Visible, continuous text-effect animation

- Added clearer travelling sheen and bounded theme-specific glyph motion to all
  17 built-in text effects. Electronic scan styles keep a steady baseline.
- Fixed retained UI repainting so visible animated messages keep updating after
  typing stops, including the cached UI path. Hidden/static text does not keep
  requesting animation redraws.
- Added Animate text effects in chat and speech bubbles under Preferences →
  Chat Media, on by default and independent of theme artwork animation.
  Reduced motion still pauses playback; the same recipe drives typing, sent
  messages and speech. Links, selection, emoji and text layout stay native.
- Verified actual emitted animation frames, palette parity, alpha/vertex limits,
  all 17 aura bounds, static mode and UI repaint lifecycle. User build and native
  visual verification remain pending; no viewer was built or launched.

## 2026-11-23 - Spaces visibility and matching chat effects

- Fixed focus ordering that could draw Spaces' dim layer over its cards. Cards
  stay above it without stealing search focus or repeating correct ordering.
- Removed internal status overlays from new and saved arrangements, hid Flow's
  chip during Overview, and gave untitled cards readable names.
- Fit Overview to the native snap area. Added throttled preview capture during
  adaptive mode and per-card retries so one unavailable window cannot block all.
- Kept one text-effect foreground palette across typing, chat history and speech
  bubbles. Light surfaces use contrast trim instead of different foreground
  colors. Links, emoji and selected text retain normal rendering.
- Nearby typing and speech now use the selected conversation font, matching
  sent messages instead of reverting to separate native font defaults.
- Added layer-executor and glyph-emitter regressions. A user build and native
  appearance/input verification remain necessary.

## 2026-11-23 - Aelo Spaces & Flow (source implementation)

- Added Spaces: animated native window overview, editable Social/Shopping/
  Creating/Play arrangements, pins, Add/Move, shared or per-space state,
  safe switching and a dock-adjacent switcher. Drafts stay in live windows.
- Added account-local storage and portable layout/tab exports. Private folder/
  conversation targets and images stay local. Unsupported state is Layout only.
- Added Flow Off/Balanced/Smooth controls for native loading work and gradual
  crowd rendering, using the existing Realism/Adaptive FPS governor. Includes
  real status/debug metrics, exclusions and scene calibration/reset.
- Added local trace export, camera replay, Inventory/Chat timing steps, a real-
  window Spaces demo and paired-run analysis with missing-data gates.
- Both features default off. Orbit exposes the controls. Default shortcuts:
  Ctrl+Shift+Space (Overview), Ctrl+Alt+1–9 (spaces), Ctrl+Shift+F7 (Flow panel).
- Policy/privacy/resource tests, SDK syntax and source-XUI geometry checks passed.
  No viewer build or native performance run was performed. Motion, relog and
  hardware acceptance await the user's build; no speed claim is made.

## 2026-11-22 - Avatar decoration build fix

- Fixed the missing profile crop-helper include in the avatar decoration
  renderer, which stopped builds with `cover` and `texCoord2f` errors.
- The portrait regression now exercises the actual crop helper and requires
  its declaring header, preserving photo aspect and fitting all 33 borders.

## 2026-11-21 - Clearer premium theme controls

- Refined all 23 native premium themes with calmer reading areas, solid input
  wells, fine illustrated trim on utility buttons and clearer selected/focus states.
- Fixed black title rails and inconsistent button ink on light premium themes.
- Simplified tiny checkbox/radio frames so their indicators remain recognizable.
- Retained each theme's original window artwork, full sculpted HUD keys, dock
  trays, compass, portrait/group card fitting and material animations.
- Verified contrast across 690 theme/state samples, native hover/motion and pixel
  resizing, profile fitting, and isolated browser fixtures. Viewer runtime checks
  remain for the user's next build; no viewer was built, installed or launched.

## 2026-11-21 - Owner controls for store viewing access

- Added Store viewing access under Owner Studio → People, including a shortcut
  to load the Aelo account connected in the same browser.
- Owners can review and change an account's allowed content ratings with an
  eligibility confirmation and recorded reason. Changes preserve display names
  and are logged; other staff and customer accounts cannot grant this access.
- Changing a browsing filter continues to respect the approved allowance and
  the block list. Permission changes take effect on the next store request.

## 2026-11-21 - Visible Creator Stores content filters

- Added Content rating beside creator search and a direct Store preferences
  button. Residents no longer need the shop's general Display dialog to find it.
- Explained when General browsing, sign-in or verified viewing permission hides
  a store. Existing account permissions and blocks continue to apply.
- History / Publish now identifies the live revision and content rating and
  refreshes that status after publishing. A filtered store remains active.
- Verified backend access rules and the generated website in isolated browsers,
  including mobile layout, saved filters and live publishing feedback.

## 2026-11-21 - Profile portrait borders and premium group cards

- Fitted all 33 built-in avatar borders to the actual transparent portrait
  opening. The photograph follows curved and irregular outlines; the complete
  illustrated ring keeps its proportions and the outer pale backing is removed.
- Reserved header space for the full portrait decoration and refitted it when
  artwork arrives, changes or is hidden by Readable mode.
- Reflowed profile groups into responsive horizontal cards. Icons and wrapped
  names now fit inside the premium artwork's cap sizes with room for motion.
- Added actual-art pixel coverage, production draw/layout harnesses and browser
  fixtures. Viewer build and in-world validation remain for the user's build.

## 2026-11-21 - Photo Studio crash on exit

- Fixed the shutdown order that let Photo Studio access the camera after it
  had been deleted. Studio now ends its session before avatar and world cleanup.
- Disconnecting cancels pending captures and restores temporary settings without
  capturing a viewpoint, resuming flycam or applying Keep view. Normal in-world
  Studio exits retain camera restoration and Keep view.
- Added isolated regression coverage for repeated cleanup, pending captures,
  missing camera/region and account changes. Updated incremental source payloads;
  viewer build and native exit validation remain for the user's build.

## 2026-11-21 - Animated decoration interiors and visible weather

- Added themed scene loops inside all 33 built-in illustrated name tags and
  all 17 illustrated chat packs. Each loop has 32 real frames, with smooth native
  interpolation, optical resolution selection and shared bounded texture caching.
- Generated six missing cute-style interiors; reused matching generated scene
  artwork for the other collections. Names, badges, portraits and chat layout
  stay steady. Animate artwork and Reduce interface motion control playback.
- Extended the background underneath the decorative rim to close empty gaps.
  Grouped messages keep continuous joins. Complete name-tag ornaments now retain
  uniform scale while narrow connector strips adapt to the reading area.
- Replaced sparse weather point tests with depth-tested billboard layers so
  rain and snow appear near the avatar as well as in open views. Choosing a
  preset or raising an effect slider now activates its local preview. Status
  explains shelter, isolation, zero intensity and paused motion.
- Added loop-pixel, native draw-state, fitting, real resizer and GPU shader
  checks, plus an animated browser preview. The previous weather shader fails
  the new nearby-snow regression check; the updated six shader variants pass.
  No viewer build, install or launch was performed.

## 2026-11-21 - Compact name tags and transparent photo review

- Removed the extra 48-pixel decoration padding from overhead name tags.
  All 33 illustrated tags now use artwork-derived insets, a shared compact
  portrait/text layout and continuous rims without mirrored side repetitions.
- Retained at least 512px source sampling for the small illustrated rims.
  Text, badges, portraits and collision bounds use the same fitted geometry;
  plain tags and speech-bubble spacing keep their existing defaults.
- Fixed the grey Photo Studio preview caused by uploading non-power-of-two
  photos directly to LLImageGL. Both interfaces now use a separate bounded,
  padded review texture with cropped UVs and the original aspect ratio.
  Saved PNG pixels, export dimensions and transparency stay unchanged.
- Added an explicit preview-upload failure message while preserving PNG saving.
  Passed 23 focused layout, SDK, matte, input and upload checks, plus a browser
  fixture using shipped name-tag artwork. No viewer build or launch was run;
  native acceptance remains for the user's incremental build.

## 2026-11-21 - Photo Studio SDK build fixes

- Fixed four compiler compatibility errors in the native presenter: mutable
  panel factory parameters, explicit tooltip/heading string arguments, and the
  inventory accessor used to classify sky, water and day-cycle presets.
- Updated the source payload checksum and retained the previous revision for
  incremental updates. The prepared viewer checkout was left untouched.
- Passed 14 isolated SDK-contract, layout, state, input and transparency checks.
  Full native compilation and runtime validation remain for the user's build.

## 2026-11-21 - Windows build lock recovery

- Diagnosed the failed incremental build as an abandoned C++ compiler holding
  `vc143.pdb` (C1041/D8050), then released that verified orphan without deleting
  downloaded dependencies, compiled objects or the PDB.
- Added OS-backed build leases for the launcher folder and working checkout.
  Overlapping attempts stop before changing source or overwriting the active log;
  stale lock files do not prevent recovery after a launcher crash.
- Added read-only compiler ownership checks before source preparation and explicit
  synchronized MSVC PDB writes. The launcher never terminates compiler processes.
- Passed 42 build guard, logging, launcher and incremental-policy checks using
  isolated fixtures and mocked build tools. No viewer build or launch was run.

## 2026-11-21 - Photo Studio native core

- Added a native camera shell with shutter/timer controls, lens presets,
  Photo, Portrait, Transparent, Selfie and Pro modes, plus a Classic fallback.
- Integrated built-in poses, owned animation playback, local joint editing,
  Windlight/EEP presets and graphics settings into Studio.
- Added Aelo shadow, precision AO, contact-depth, glint, reflection and bloom
  controls with temporary-setting restoration and login recovery for the
  graphics/camera-setting journal.
- Added checkerboard review, background PNG encoding, capture cancellation,
  guarded preset callbacks and shared Origin entry/exit transitions.
- Passed 13 isolated policy/resource/input/transparency checks. Native runtime
  testing awaits the user build. Tiled 8K, async GPU readback, the full gallery/
  editor and redesigned 20-person sessions remain later redesign phases.

## 2026-11-20 - Creator Stores

- Added a structured Creator Store builder with free basic branding, store
  pictures, separate directory thumbnails, hero/section banners, backgrounds,
  curated styles/fonts, collections, approved page blocks and masked stickers.
- Added a native Creator Stores directory and store pages, plus Store Studio in
  Orbit/command search. Existing shop Stores navigation supports the new service
  and retains Legacy access.
- Added source-preserving image processing, real resolution tiers, quality
  fallbacks, bounded animated artwork, muted video processing and private media
  delivery with audience checks.
- Added private autosaved drafts, undo/redo, optimistic revision conflicts,
  restore/history, exact-version owner review, publishing, temporary schedules,
  draft-only team editors and platform reset/report tools.
- Added optional validated store-only theme packs using the existing checkout.
  Visitors do not need to buy a creator's store theme.
- Added browser/source/schema/permission checks and private nightly store audits.
  Native controls require a new viewer build; in-world acceptance remains listed
  in docs/creator-stores/test-checklist.md.


## Photo, weather and placement tools · November 20, 2026

- Added **Shared Photo Sessions** for a host and up to four nearby guests: invitation consent, optional camera following and group poses, a shared countdown, and local Snapshot Studio previews. Camera and pose control restore when leaving; taking over the camera stops following. Private session coordination is deployed on Railway. Pictures and inventory are not relayed.
- Added **Weather Studio** with local rain, snow, mist, surface sheen, wind, motion controls, saved presets and shelter detection. Precipitation respects scene depth. Reduced Motion pauses movement, weather defaults off on a new login, and transparent isolation captures exclude it.
- Added **Smart Surface Placement** in Orbit and Creator Mode: click a surface, inspect a cyan ghost, adjust the contact face, angle, gap and grid, then apply through normal edit permissions. Selection and transform changes cancel stale previews. Supports a single world object or linkset, with native Undo.
- Added Snapshot Studio shortcuts for sessions and weather, and expanded Creator Mode's dock layout for the new placement tool.
- Fixed the Replay help-text compiler error found during the authorized incremental build. Builds now preserve full compiler output in **aelo-latest-build.log**, with previous attempts in **build-logs/**.
- Windows incremental build **26.5.0.263242235** passed, along with service, shader, resource and layout checks. The viewer was not launched. See [tool instructions and limits](docs/photo-weather-placement.md) and the [validation report](docs/validation/photo-weather-placement-2026-11-20.json); in-world multiplayer, visual and GPU-performance testing remain separate checks.

## Creator Mode preview source · November 19, 2026

- Added the first native Creator Mode stage: menu/toolbar/Orbit entry points, a configurable Ctrl+Alt+E toggle, creator dock, token-driven inspector surfaces, setup interests, workspace presets, private local notes and mode restoration.
- Roleplay needs pause through a separate mode lease. Returning preserves the player's own pause setting. Existing creator tools and native upload permissions/charges remain in use.
- Added face-aware quick actions, numbered diffuse thumbnails and scale/rotation handles in the existing throttled UV preview. Classic Edit can switch live through a deferred editor rebuild. Reopening the editor refreshes native control state.
- Source-only preview: no build or native visual/performance pass has been run. Extended history, the new texture-card browser, advanced gizmos and remaining full-brief work are listed in [Creator Mode implementation status](docs/creator-mode/implementation-status.md).

## Alpha 0.83 follow-up · November 18, 2026

Changes since the previous saved changelog below. Viewer entries describe the current source kit and require a matching viewer build. The website outfit-review update is deployed. In-world testing and an actual macOS compile remain separate checks; these notes do not claim measured FPS gains or complete visual parity with mockups.

### Outfit Catalog and sharing

- Outfit Catalog browsing is native inside the viewer, accessible from Orbit's Inventory expansion, command search, and Outfits. Existing catalog links clicked in Aelo open the native card.
- Browse New outfits, Trending, Staff picks, Following, Favorites, and My uploads. Search by title, creator, or outfit code, with style, fit, presentation, occasion, and season filters. Cards use paged results and lazy, cached thumbnails.
- Share selected outfit pieces with a photo, resolved creator credits, and optional Marketplace or store links. Outfit codes open the same hosted card. **Select all**, **Clear**, and a selected-piece count simplify large outfits, including pieces that finish loading later.
- **My uploads** includes private and pending cards. Upload results display the outfit code and provide a route back to the card. Private upload, shared links, and public submission have clearer labels and states.
- Existing General-rated cards can be submitted with **Publish to Discover** without re-uploading their photo or changing their code. The publication action stays above **Share current outfit**, outside the details scroller.
- Website owners approve submissions in **Owner Studio → Outfit Catalog → Needs approval**, using their existing website owner login or recovery key. No owner-avatar login is required. The workspace includes photo and turntable previews, product credits, report reasons, search, pagination, Published/Rejected views, confirmation, and audited approval/removal.
- Private, friends-only, and unlisted cards stay out of the public-listing review workspace. Public discovery exposes approved General thumbnails; details and spins use signed-in access checks. Aelo blocks and on-device SL mutes remain separate.
- Catalog sign-in shows a persistent account status, prevents duplicate verification attempts, supports cancellation, and handles pending or expired challenges. A stale account refresh cannot clear a newer token.

### Local outfit previews and Rig Preview

- Preview the currently loaded outfit locally in 3D. Orbit and zoom the camera, choose standing/T/A poses, adjust lighting and background, and capture 24 angles automatically from a front-facing starting view.
- Shared turntables contain rendered pictures, not downloadable avatar geometry. A still-photo fallback remains available.
- Rig Preview has a Simple workflow, saved body-part choices, optional worn pieces, standard body-region fallbacks, and Advanced controls. Head, torso, hands, and feet are handled independently.
- A remembered body declaration can drive the optional self-only local body mask. It does not change another resident's view of the avatar.
- Added local revision history, notes, reload, and camera-preserving comparison for creator imports.
- Whole-outfit capture shares a bounded geometry allowance across attachments, skips fully hidden legacy faces, and identifies oversized items rather than silently omitting visible geometry. Photo Studio is available when a full capture cannot fit.
- **Shoe Contact** is directly accessible in **Orbit → Menu** with **Detect footwear**, separate automatic height adjustment, a one-shot ground snap, and detailed loading/classification feedback.

### Creator workflows and Instant Replay

- Product Packaging has **Builder**, **Checks**, and **Buyer preview** views, delivery templates, folder/item selection, permission checks, reviewed fixes, move undo, and checklist export. Layout fixes separate the delivery heading, folder status, draft contents, and navigation.
- The existing **Outfits → Edit Outfit** editor is the shared clothing-ordering surface, with a Vault shortcut. Same-type drag ordering has a ghost and insertion feedback; Alt+Up/Down and session Ctrl+Z/Ctrl+Y history are supported.
- **Attach here** lists attachment points and their occupancy. **Take off** uses the native removal flow, and **Tattoo areas** shows the system tattoo's assigned texture regions. Roleplay wardrobe restrictions remain in force.
- Instant Replay adds an opt-in rolling capture, 15/30-second targets, 720p/1080p and 30/60 FPS choices, capture-layer presets, review playback, trimming, and local MP4/GIF export. Export requires a local FFmpeg executable; actual clip length and quality depend on the memory budget and performance.
- Roleplay's **Home Tool** brings setup guidance, object assignment, room drawing, quick food labeling, themed actions, and difficulty presets together. Detailed per-zone/item rates and existing serving/disposal settings remain available.

### Profiles, decorations, and themes

- Profile Showcase uses a responsive layout with a compact header, Activity, expandable About, searchable group tiles, and inline details. Real Life remains a separate tab. Readable/Legacy options and Full artwork, Subtle, and Plain presentation remain available.
- Profile decoration reads apply audience and Aelo block checks automatically, with the existing local SL-block checks retained.
- Free sticker placement keeps original saved coordinates and supports up to 30 elements, scale, rotation, flips, opacity, group selection, and undo/redo. Stickers now draw above the profile's artwork, frames, content, and Activity media. They remain clipped to the profile itself.
- Hosted profile frames gain source-dimension validation, sharper static companions, preserved corner geometry, owner warnings, and simplified rendering when the available artwork cannot fit safely. Recovery and replacement of every legacy hosted master remain ongoing work.
- Refreshed premium artwork for **Deep Current**, **Velvet Hour**, **Crimson Court**, **Gothic Eclipse**, and **Velvet Senpai**, with theme-specific animated artwork for their interface pieces.
- Updated Aelo branding uses the new abstract logo and matching wordmark. The website entrance uses the symbol by itself.

### Graphics and performance controls

- Cinematic Graphics adds **Precision contact AO**, local **Timings**, and optional **Adaptive FPS** controls.
- GPU timing reads wait for available results instead of blocking the frame. The readout includes shadow maps, lighting/AO, post-processing, and render-target allocation information.
- Adaptive FPS defaults off. Under sustained GPU load it can reduce reflection sampling, shadow distance, and AO sampling, then restore them as load eases. Adaptation pauses during capture and Photo Mode.
- The cached UI target keeps native window dimensions independently of the scene-resolution divisor, helping preserve interface sharpness when the scene is rendered at reduced resolution.

### Website and distribution

- Added the Aelo viewer website with a logo entrance, moving procedural background, animated transition into the page, light/dark mode, and a searchable Features page.
- Downloads and release history support Windows, macOS, and Linux entries with OS/architecture-specific links. Release Studio manages drafts, publication, release notes, source links, and optional checksums; installer files remain hosted on GitHub Releases or an approved asset host.
- Owner Studio can permanently delete alpha access keys, in addition to revoking them.
- Catalog connection and Chrome verification routing were corrected while retaining certificate and trusted-service checks.

### Stability and latest build-dependent fixes

- Fixed the catalog-related startup crash caused by URL registration running before font initialization.
- Outfit photo fitting now stays inside the image control's current bounds instead of moving the control to cached coordinates that can overlap drawer buttons.
- Unpacking **Accept / Keep** delivery prompts now use central undocked placement instead of the bottom-right notification dock, including offers from the user's own objects. Keep/Discard responses are unchanged.
- The latest sign-in, publication-bar, preview-placement, and unpacker-popup changes are prepared in the source kit. Build the matching viewer to receive them; no automatic viewer build or installation was run for these follow-ups.

## Alpha 0.83 · November 14, 2026

Changes since the Orbit UI redesign. This alpha uses the Second Life 26.5.0.42122621216 codebase.

### Orbit and navigation

- Orbit adds customizable tool rails, a bottom action dock, a compass, status controls, a command wheel, and Fast Travel. Adjust dock and button sizes separately. Switch between Orbit and Classic at any time.
- The searchable command palette opens with **Ctrl+Alt+K**. **Go to** opens with **Ctrl+Shift+K** and brings landmarks, favorites, recent destinations, and SLURL previews together. **Ctrl+K** still opens Camera Controls.
- The portrait menu links to your profile, availability, Activity, and **Switch Accounts**, which uses the viewer's saved logins. The volume mixer offers mute all and separate controls for voice, media, music, and other viewer sounds.
- Dock hover and press feedback follows the active theme. Scripted object menus are positioned within the viewer, and more windows support independent scaling.

### Chat and notifications

- Redesigned Conversations with a searchable chat list, clearer unread and typing indicators, and a composer with emoji and GIF controls.
- KLIPY GIFs play directly inside chat cards. Enable **Automatically load KLIPY GIFs directly in chat** in **Preferences → Chat media**, or use **Load KLIPY GIF** on a message. The inline card uses the full space for the animation.
- Chat text effects can preview while you type. Grouped, Framed, Compact, and Legacy message styles let you choose how messages are laid out.
- Quick Chat lets you type in-world without opening the full Nearby Chat window. Region arrival messages use resident names when available.
- Orbit notifications show the sender and unread count. Hover or focus a preview to read the message. The bell opens history, per-category settings, snooze, and Do Not Disturb. Accepted and declined teleport offers now clear their associated notifications and unread counts.

### Themes and interface

- **Kitty Hotline** has animated cat-ear dock buttons with distinct hover and active states. The viewer loads the artwork with the rest of the theme.
- Theme frames preserve their corners and edges when resized. Chat bubbles, tooltips, and window borders use simpler shapes when artwork cannot fit cleanly.
- Aelo Studio has searchable theme cards, ownership and style filters, and favorites. Purchased and downloaded themes appear in the same gallery. A viewer with theme download support can install catalog theme updates without a viewer rebuild.
- **Arcade Cabinet**, **Paper District**, **Sample Room**, **Night Service**, and **Kitty Hotline** have matching artwork and decoration sets prepared for the shop. Availability follows the shop catalog. Official themes can be published, updated, or removed through Owner Studio.
- Theme customization includes cursor artwork, dock backgrounds, button shapes, and window controls. Choose an animated GIF wallpaper for the login screen or Home.
- Fixed cramped and clipped labels across Preferences, including Graphics, Voice, Privacy, Movement, and Roleplay.

### Creator tools and graphics

- **Pose Stand** adds a T-pose and ten other fitting poses, with an optional movement lock. Search for **Pose Stand** in Orbit to open it.
- **Edit Studio** adds a choice of left, top, or icon-only tool placement, with clearer labels and shortcuts for finding properties and commands.
- **Bulk Mesh Upload** has separate queue and results views, clearer per-file fee quotes, and a review step before retrying an upload with an uncertain result. **Rig Preview** has **Fit model** and **Focus view** controls, plus a finger wiggle, run, jumping jacks, and fitting poses for testing a rig.
- Cinematic Graphics adds **Aelo shadows & contact lighting**, a **Material glints** slider, and preview modes for inspecting shadows and ambient occlusion.

### Animation Overrider

- The AO recovers interrupted stand playback and keeps a local recovery copy of saved sets. Missing animation assignments are reported in the AO window. The AO also supports a Typing slot and Firestorm set import.
- Wardrobe & Vault protects animation items and links used by saved AO sets from being moved to Trash during batch cleanup.

### macOS

- The build launcher prefers Python 3.12. The build and DMG scripts include the compiler and packaging fixes used to complete the earlier Mac build, including the VLC plugin cache and resource placement fixes.
- The Mac source and packaging checks passed for [the November 14 Mac source revision](https://github.com/ClassDotJava/Aurexa-Mac-083-GitHub-20261106/commit/cc6f2765b6afa0ccb1af5b3b6658a13473640c54).

### Latest source changes

- **Origin animations** open and close windows from their launchers. Minimized windows return to their dock shortcut or a labeled chip. The same motion covers Orbit drawers, tabs, menus, and tooltips, and adapts under load.
- In **Aelo Studio → Window animations**, select **Scale**, **Genie**, or **Fade**, adjust speed and intensity, and use **Replay** for a full-size preview. Aelo explains when system motion is limiting the effect. You can change that behavior for Aelo, or select Legacy transitions. The viewer's reduced-motion setting still takes priority.
- Orbit Search and the command palette open the native Model, Image, Sound, Animation, Material, and Multiple Files upload tools. The mesh preview can finish loading after being closed.
- Edit Studio keeps the properties pane responsive after deselecting and reselecting an object. The wheel scrolls the properties page over editable fields, and object inventory keeps its native scrolling.
- **Cinematic Graphics** adds a **Cinematic** quality preset, **Contact depth**, and **Highlight bloom**. The lighting pass adds short-range sun and moon contact shadows, improves ambient occlusion, and uses material roughness and viewing angle to shade PBR reflections near contacts. **Aelo shadow sharpness** and **Shadow map resolution** adjust edge filtering and detail separately. The window shows the active map size.
- Equipped chat frames carry through grouped messages from the same sender.
- Equipped profile card backgrounds replace the default panel fills in every theme. Moonveil and other shop frames keep their original artwork and border proportions. Inventory item menus fade in place and dismiss immediately.

These latest changes are in the Windows and Mac source kits. Availability in an installed viewer depends on its build.

For older releases, see the [Aelo feature history](AELO_FEATURE_HISTORY.md).
