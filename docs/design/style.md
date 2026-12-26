# The style of Skerry

**Mood taken over** (from the screenshots of the ApexDownloader): dark, slightly blue areas that differ only in brightness. Content is on rounded cards, and the bar at the top blends into the window without an edge. Color appears only where it means something.

**What Skerry does differently:**

- Areas instead of lines: Skerry separates parts by brightness and space, not by the fine frames of the model.
- Filled, colorful icons with gradients instead of thin outline icons.
- Folders are tiles in a grid, not a menu list.
- Cool blue by default instead of yellow, plus more color styles. Light is equal to dark and tuned separately.
- Slightly softer corners and more room around groups, but dense file lists.

**Window buttons:** plain line symbols in the text color, a rounded hover area, red only for closing. The clickable area reaches into the corner of the window even where the visible one is smaller.

**Glow:** Two soft lights, at the top left in the accent color (`WindowGlow`), at the bottom right in a second color of the style (`CornerGlow`). Text on them must keep a contrast of 4.5:1, which the tests check.

**Header:** Navigation, address and search are in the title bar, so that only tabs and files are below it. The search is narrow and gets wider only while it is in use.

**Color styles and themes:** The six color styles share the same look. In addition there is "Custom" with four colors to choose. Skerry warns there if the contrast is too low, but forbids nothing.

The theme determines what the areas are made of and goes with every color style. "Standard" is opaque. "Glass" is frosted glass: the blurred screen behind the window shines through, areas and tiles are slightly brightened, and the edges catch light at the top left. Dialogs and menus are glass too, but denser; only menus that reach beyond the window and small flyouts are opaque. If the transparency effects are off in Windows, Skerry shows the blurred wallpaper of the desktop instead, and a warning symbol next to the choice explains where to turn them on. Text must keep a contrast of 4.5:1 on every glass area up to the default transparency; nobody can guarantee that for background images.
