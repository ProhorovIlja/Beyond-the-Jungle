"""Generate two locally patched MIT recomp-ui provider sources at the exact E20 pin.
No download, external commands, or writes into the upstream checkout.
"""
import argparse
import hashlib
from pathlib import Path

PINS = {
    "psx_menu_provider.cpp": "688e448ccd771a58ab4ce625aefb047716c4729e",
    "psx_menu_provider_imgui.cpp": "e370961adbc5c6fb019b0a4269069392bc40ca48",
}


def git_blob(data):
    return hashlib.sha1(b"blob " + str(len(data)).encode() + b"\0" + data).hexdigest()


def replace_once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f"source anchor not unique: {old[:80]!r}")
    return text.replace(old, new, 1)


def model_patch(s):
    pairs = [
        ('#include "common/recomp_runtime_ui_internal.h"',
         '#include "common/recomp_runtime_ui_internal.h"\n#include "settings_provider_bridge.hpp"\n#include "stock_save_controls.hpp"'),
        ('PsxHostVideoSettings g_video{};', 'PsxMenuHost g_enh_host{};\nenh::StockSaveControls g_state;\nPsxHostVideoSettings g_video{};'),
        ('+ kSessionRowCount];', '+ kSessionRowCount + 1];'),
        ('int cb_get(void *, const RecompRuntimeUiItem *item, int *out) {',
         '''int cb_get(void *, const RecompRuntimeUiItem *item, int *out) {
    if (is(item, RECOMP_RUNTIME_UI_KEY_STATE_SLOT)) { *out = g_state.slot(); return g_state.count() > 0; }'''),
        ('int cb_set(void *, const RecompRuntimeUiItem *item, int v) {',
         '''int cb_set(void *, const RecompRuntimeUiItem *item, int v) {
    g_state.cancel();
    if (is(item, RECOMP_RUNTIME_UI_KEY_STATE_SLOT)) {
        if (!g_state.select(v, g_restart != 0)) return 0;
        return 1;
    }'''),
        ('int cb_enabled(void *, const RecompRuntimeUiItem *item) {',
         '''int cb_enabled(void *, const RecompRuntimeUiItem *item) {
    if (is(item, RECOMP_RUNTIME_UI_KEY_STATE_SLOT) || is(item, RECOMP_RUNTIME_UI_KEY_SAVE_STATE))
        return !g_restart && g_state.available();
    if (is(item, RECOMP_RUNTIME_UI_KEY_LOAD_STATE)) return !g_restart && g_state.can_load();'''),
        ('        g_restart_armed = false;\n        const int mounted',
         '        g_restart_armed = false;\n        g_state.opened(false);\n        const int mounted'),
        ('    g_host = host;',
         '    g_host = host;\n    (void)g_state.attach(host);'),
        ('    cfg.window_scale_max = 4;',
         '''    cfg.window_scale_max = 4;
    if (g_state.count() > 0) {
        cfg.state_slot_count = g_state.count();
        cfg.features |= RECOMP_RUNTIME_UI_STANDARD_STATE_SLOT | RECOMP_RUNTIME_UI_STANDARD_SAVE_STATE |
                        RECOMP_RUNTIME_UI_STANDARD_LOAD_STATE;
    }'''),
        ('int cb_action(void *, const RecompRuntimeUiItem *item) {',
         '''// Keep original provider policy and working copy in sync with panel edits.
int enhanced_session_set(int setting, int value) {
    const int rc = g_host->session_set(setting, value);
    if (rc == PSX_MENU_SESSION_AT_RESTART) g_restart |= kSessionRestart;
    return rc;
}
unsigned enhanced_video_apply(const PsxHostVideoSettings *next) {
    const unsigned bits = g_host->video_apply(next);
    g_video = *next;
    if (!(bits & PSX_MENU_RESTART_AFTER_MATCH))
        g_restart = (g_restart & kSessionRestart) |
            (bits & (PSX_VIDEO_RESTART_RENDERER | PSX_VIDEO_RESTART_RESOLUTION | PSX_VIDEO_RESTART_THREADS));
    return bits;
}
int cb_action(void *, const RecompRuntimeUiItem *item) {
    if (is(item, RECOMP_RUNTIME_UI_KEY_SAVE_STATE) || is(item, RECOMP_RUNTIME_UI_KEY_LOAD_STATE)) {
        using R = enh::StockSaveControls::Result;
        const bool load = is(item, RECOMP_RUNTIME_UI_KEY_LOAD_STATE);
        char msg[100];
        std::snprintf(msg, sizeof msg, "%s slot %d? Press again.",
                      load ? "Load (discard current progress)" : "Save/overwrite", g_state.slot());
        const bool confirmed = recomp_runtime_ui_confirm(g_ui, item, msg) != 0;
        const auto result = g_state.request(load, g_restart != 0, confirmed);
        if (result == R::queued) { close_menu(); return 0; } // host reports actual completion
        if (result == R::confirm || result == R::changed) {
            // Existing UI owns confirmation prompt/lifetime. Re-arm it if
            // selection or slot metadata invalidated the previous consent.
            if (confirmed) {
                if (result == R::changed) std::snprintf(msg, sizeof msg,
                    "Slot %d changed. Press again to %s.", g_state.slot(), load ? "load" : "save/overwrite");
                (void)recomp_runtime_ui_confirm(g_ui, item, msg);
            }
        } else if (result == R::empty) status("No state reported in this slot");
        else status("Save/load refused or unavailable");
        return 0;
    }
    g_state.cancel();
    if (g_host && is(item, "enh.settings")) {
        g_enh_host = *g_host;
        if (g_host->session_set) g_enh_host.session_set = enhanced_session_set;
        if (g_host->video_apply && !g_vsync_overridden) g_enh_host.video_apply = enhanced_video_apply;
        else g_enh_host.video_apply = nullptr;
        (void)enh::settings::integration::bridge().open(&g_enh_host);
        return 0;
    }'''),
        ('    } else {\n        if (g_paused && g_host->set_paused)',
         '    } else {\n        enh::settings::integration::bridge().close();\n        g_state.cancel();\n        if (g_paused && g_host->set_paused)'),
        ('        if (g_restart) {\n            g_restart = 0;',
         '        if (g_restart && !netplay()) {\n            g_restart = 0;'),
        ('    cfg.extra_items = g_items;',
         '''    g_items[n++] = {"enh.settings", "Graphics", "Settings panel",
        "Open the tabbed display, graphics and audio settings.",
        RECOMP_RUNTIME_UI_ACTION, 0, 0, 0, nullptr, 0, nullptr};
    cfg.extra_items = g_items;'''),
        ('    if (!g_ui) { g_host = nullptr; return 0; }\n    return 1;',
         '    if (!g_ui) { g_state.detach(); g_host = nullptr; return 0; }\n    enh::settings::integration::bridge().attach(window);\n    return 1;'),
        ('    return g_ui && recomp_runtime_ui_is_open(g_ui);',
         '    enh::settings::integration::bridge().tick();\n    if (g_ui && recomp_runtime_ui_is_open(g_ui)) g_state.refresh_policy(g_restart != 0);\n    return g_ui && recomp_runtime_ui_is_open(g_ui);'),
        ('    g_ui = nullptr;\n    g_host = nullptr;',
         '    enh::settings::integration::bridge().detach();\n    g_state.detach();\n    g_ui = nullptr;\n    g_host = nullptr;'),
        ('extern "C" const PsxMenuProvider *recomp_ui_psx_menu_provider(void)',
         '''extern "C" void enh_settings_provider_set_controller(int assigned, std::uint64_t id) {
    std::lock_guard<std::mutex> lk(rui_psx::lock());
    enh::settings::integration::bridge().preferred(assigned ? std::optional<std::uint64_t>(id) : std::nullopt);
}
extern "C" const PsxMenuProvider *recomp_ui_psx_menu_provider(void)'''),
        ('void input(int in) {\n    if (!g_ui) return;',
         'void input(int in) {\n    if (!g_ui) return;\n    if (in != RECOMP_RUNTIME_UI_INPUT_ACCEPT && g_state.cancel()) recomp_runtime_ui_set_status(g_ui, "");'),
        ('int p_event(void *, const void *ev) { return sdl_event(ev); }',
         '''int p_event(void *, const void *ev) {
    if (ev) {
        const auto event = enh::stock_menu::sdl::translate(ev, 0);
        if (event.kind == enh::stock_menu::Kind::focus || event.kind == enh::stock_menu::Kind::removed) {
            std::lock_guard<std::mutex> lk(lock());
            if (g_state.cancel() && g_ui) recomp_runtime_ui_set_status(g_ui, "");
        }
    }
    return sdl_event(ev);
}'''),
        ('    recomp_runtime_ui_handle_input(g_ui, (RecompRuntimeUiInput)in, 1, 0);',
         '''    if (enh::settings::integration::bridge().legacy(in)) return;
    const int prior_slot = g_state.slot();
    recomp_runtime_ui_handle_input(g_ui, (RecompRuntimeUiInput)in, 1, 0);
    if (g_state.slot() != prior_slot) {
        char msg[96];
        std::snprintf(msg, sizeof msg, "Slot %d selected: %s (not saved)",
            g_state.slot(), g_state.occupied() ? "occupied" : "no state reported");
        status(msg);
    }'''),
    ]
    for old, new in pairs:
        s = replace_once(s, old, new)
    e23 = [
        ('#include "stock_save_controls.hpp"', '#include "stock_save_controls.hpp"\n#include "stock_resolution.hpp"'),
        ('enh::StockSaveControls g_state;', 'enh::StockSaveControls g_state;\nenh::StockResolution g_resolution;'),
        ('+ kSessionRowCount + 1];', '+ kSessionRowCount + 2];'),
        ('    if (is(item, RECOMP_RUNTIME_UI_KEY_STATE_SLOT)) { *out', '    if (is(item, "enh.native_resolution")) { *out = g_resolution.current(); return *out >= 0; }\n    if (is(item, RECOMP_RUNTIME_UI_KEY_STATE_SLOT)) { *out'),
        ('    g_state.cancel();\n    if (is(item, RECOMP_RUNTIME_UI_KEY_STATE_SLOT))', '''    g_state.cancel();
    if (is(item, "enh.native_resolution")) {
        using R = enh::StockResolution::Request;
        auto r = g_resolution.request(v);
        status(r == R::queued ? "Resolution requested; waiting for catalog readback" :
               r == R::uncertain ? "Request not confirmed live; verify in launcher" :
               "Resolution change unavailable");
        return 0; // do not let the stock model claim Saved
    }
    if (is(item, RECOMP_RUNTIME_UI_KEY_STATE_SLOT))'''),
        ('    if (is(item, RECOMP_RUNTIME_UI_KEY_STATE_SLOT) || is(item, RECOMP_RUNTIME_UI_KEY_SAVE_STATE))', '    if (is(item, "enh.native_resolution")) return g_resolution.writable();\n    if (is(item, RECOMP_RUNTIME_UI_KEY_STATE_SLOT) || is(item, RECOMP_RUNTIME_UI_KEY_SAVE_STATE))'),
        ('int enhanced_session_set(int setting, int value) {', '''int enhanced_session_get(int setting, int* value) {
    if (g_resolution.catalog() && setting == PSX_MENU_SESSION_INTERNAL_RESOLUTION) return 0;
    return g_host->session_get(setting, value);
}
int enhanced_session_set(int setting, int value) {
    if (g_resolution.catalog() && setting == PSX_MENU_SESSION_INTERNAL_RESOLUTION) return 0;'''),
        ('        g_enh_host = *g_host;', '        g_enh_host = *g_host;\n        if (g_host->session_get) g_enh_host.session_get = enhanced_session_get;'),
        ('        g_state.opened(false);', '        g_state.opened(false);\n        g_resolution.opened();'),
        ('    if (host->launcher_game_info) host->launcher_game_info(&gi);', '    if (host->launcher_game_info) host->launcher_game_info(&gi);\n    g_resolution.attach(host, gi.mods);'),
        ('        for (size_t i = LOOK_FIRST; i < kSessionRowCount; ++i) g_items[n++] = g_session_rows[i];', '''        for (size_t i = LOOK_FIRST; i < kSessionRowCount; ++i) {
            if (g_resolution.catalog() && is(&g_session_rows[i], "graphics.internal_resolution")) continue;
            g_items[n++] = g_session_rows[i];
        }'''),
        ('    g_items[n++] = {"enh.settings",', '''    if (g_resolution.count() > 0) {
        g_items[n++] = {"enh.native_resolution", "Graphics", "Internal resolution",
            "Native runtime choices. Auto can adjust to frame load; Match display uses monitor height. Overrides may win. "
            "Value is the selected preference, not the effective GPU resolution. Edit offline only.",
            RECOMP_RUNTIME_UI_CHOICE, 0, g_resolution.count()-1, 1, g_resolution.choices(),
            static_cast<size_t>(g_resolution.count()), nullptr};
    }
    g_items[n++] = {"enh.settings",'''),
        ('    if (g_ui && recomp_runtime_ui_is_open(g_ui)) g_state.refresh_policy(g_restart != 0);', '''    if (g_ui && recomp_runtime_ui_is_open(g_ui)) {
        g_state.refresh_policy(g_restart != 0);
        if (g_resolution.owner_tick()) status("Resolution preference reported by host; effective scale may differ");
    }'''),
        ('    g_state.detach();\n    g_ui = nullptr;', '    g_state.detach();\n    g_resolution.detach();\n    g_ui = nullptr;'),
        ('if (!g_ui) { g_state.detach(); g_host = nullptr;', 'if (!g_ui) { g_state.detach(); g_resolution.detach(); g_host = nullptr;'),
    ]
    for old, new in e23:
        s = replace_once(s, old, new)
    return s


def draw_patch(s):
    pairs = [
        ('#include "psx_menu_imgui_display.h"', '#include "psx_menu_imgui_display.h"\n#include "settings_provider_bridge.hpp"'),
        ('    const bool open = recomp_runtime_ui_is_open(ui) != 0;',
         '''    const bool open = recomp_runtime_ui_is_open(ui) != 0;
    return enh::settings::integration::bridge().event(e, open, [](int a){ input(a); });
#if 0 // unused original input path; sole dispatcher is E19/E21'''),
        ('#endif\n}\n\nvoid draw(int w, int h)', '#endif\n#endif // unused original input path\n}\n\nvoid draw(int w, int h)'),
        ('    io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);',
         '    enh::settings::integration::bridge().before_frame(io);'),
        ('    recomp_runtime_ui_render_imgui(ui);',
         '    if (!enh::settings::integration::bridge().draw()) recomp_runtime_ui_render_imgui(ui);'),
    ]
    for old, new in pairs:
        s = replace_once(s, old, new)
    # Original input-only declarations are never used with E21 routing.
    s = replace_once(s, 'unsigned g_pad_held = 0;', '[[maybe_unused]] unsigned g_pad_held = 0;')
    s = replace_once(s, 'int key_input(int key)', '[[maybe_unused]] int key_input(int key)')
    return s


def prepare(root, out):
    root, out = root.resolve(), out.resolve()
    # Avoid accidental overwrite of upstream source, including via symlinks.
    if root == out or root in out.parents:
        raise ValueError("output must be outside recomp-ui checkout")
    files = root / "src/consoles/psx"
    results = {}
    for name, expected in PINS.items():
        data = (files / name).read_bytes()
        # Git for Windows can convert LF to CRLF on checkout.
        if git_blob(data) != expected:
            data = data.replace(b"\r\n", b"\n")
        if git_blob(data) != expected:
            raise ValueError(f"unexpected upstream blob {name}: {git_blob(data)}")
        patch = draw_patch if name.endswith("_imgui.cpp") else model_patch
        results[name] = patch(data.decode("utf-8"))
    out.mkdir(parents=True, exist_ok=True)
    for name, content in results.items():
        dest = out / name
        if dest.is_symlink() or dest.exists() and not dest.is_file():
            raise ValueError(f"unsafe destination: {dest}")
    for name, content in results.items():
        (out / name).write_bytes(content.encode("utf-8"))
    return len(results)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--ui-root", type=Path, required=True)
    p.add_argument("--out", type=Path, required=True)
    args = p.parse_args()
    print(f"Pinned provider sources generated: {prepare(args.ui_root, args.out)}")
