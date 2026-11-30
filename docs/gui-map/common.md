# Common windows and rendering

The in-world shell at `0x3367f0` routes to notifications at `0x33d6e6`, objectives at `0x33d706`, and screenshot/time-lapse controls at `0x33d6c6`. It calls the window router `0x71f8e0` at `0x33bfec`. The window router reads the type at object offset `+0x34` and dispatches to bodies. Building action strips have their own shared renderer `0x72ede0`.

## Shared popup body

The in-world frame calls `0x3ef90` at `0x33dcab`. The controller prepares the popup frame, loads a body function from object offset `+0x80`, and invokes it at `0x3efad`. When the slot is empty, it calls the stock two-choice body at `0x3e0f0`. After the body, the shared shell reads acceptance from `+0x48`. Its result handler calls a separate apply callback through `+0x78` with user state from `+0x70`.

`hookPopupBody` covers the stock fallback and installed bodies through this controller. Pass RVA zero to observe or replace every body in the family. Pass the callback owner's RVA for a specific body. The native shell still owns popup selection, acceptance and cleanup. See the [object guide](objects.md) for verified installations of body callbacks.

## Other common paths

| View | Body | Anchor |
| --- | --- | --- |
| Notification history | `0x3a4260` | Sort and row hit tests, filters, page count |
| Notification detail | `0x4f11c0` | Burn message at `0x4f1412`, locate event at `0x4f15a1` |
| Delete notification history | `0x834010` | Router type `0x19` at `0x720350` |
| Objective list | `0x3a6370` | Empty state at `0x3a70b1` |
| Tutorial complete | `0x83b080` | Router type `0x1b` at `0x720372` |
| Screenshot and time-lapse | `0x3a35b0` | Screenshot, saved camera position, prefix, enable, and frequency |
| Front-end, world, and road-sign icon loaders | `0x27afb0`, `0x2b1dd0`, `0x2bc4d0` | Named managed-texture paths |
| Debug timing overlay | `0x328510` | FPS, frame duration, render, synchronized and refresh timing |
| Platform file chooser | `0xe4b00`, `0x2483a0`, `0x283580`, `0x283770` | COMDLG32 wide and ANSI input file dialogs |

[Review records](../../data/gui-map/common.json) also include save-version and missing-Workshop warnings, apply-settings variants, building caption and storage prompts, editor script operations, campaign rewards, alert composers, and subtype routes whose labels come from game state.
