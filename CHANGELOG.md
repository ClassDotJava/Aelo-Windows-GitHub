# Aelo Viewer changelog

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
