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
         '#include "common/recomp_runtime_ui_internal.h"\n#include "settings_provider_bridge.hpp"'),
        ('PsxHostVideoSettings g_video{};', 'PsxMenuHost g_enh_host{};\nPsxHostVideoSettings g_video{};'),
        ('+ kSessionRowCount];', '+ kSessionRowCount + 1];'),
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
    if (g_host && is(item, "enh.settings")) {
        g_enh_host = *g_host;
        if (g_host->session_set) g_enh_host.session_set = enhanced_session_set;
        if (g_host->video_apply && !g_vsync_overridden) g_enh_host.video_apply = enhanced_video_apply;
        else g_enh_host.video_apply = nullptr;
        (void)enh::settings::integration::bridge().open(&g_enh_host);
        return 0;
    }'''),
        ('    } else {\n        if (g_paused && g_host->set_paused)',
         '    } else {\n        enh::settings::integration::bridge().close();\n        if (g_paused && g_host->set_paused)'),
        ('        if (g_restart) {\n            g_restart = 0;',
         '        if (g_restart && !netplay()) {\n            g_restart = 0;'),
        ('    cfg.extra_items = g_items;',
         '''    g_items[n++] = {"enh.settings", "Graphics", "Settings panel",
        "Open the tabbed display, graphics and audio settings.",
        RECOMP_RUNTIME_UI_ACTION, 0, 0, 0, nullptr, 0, nullptr};
    cfg.extra_items = g_items;'''),
        ('    if (!g_ui) { g_host = nullptr; return 0; }\n    return 1;',
         '    if (!g_ui) { g_host = nullptr; return 0; }\n    enh::settings::integration::bridge().attach(window);\n    return 1;'),
        ('    return g_ui && recomp_runtime_ui_is_open(g_ui);',
         '    enh::settings::integration::bridge().tick();\n    return g_ui && recomp_runtime_ui_is_open(g_ui);'),
        ('    g_ui = nullptr;\n    g_host = nullptr;',
         '    enh::settings::integration::bridge().detach();\n    g_ui = nullptr;\n    g_host = nullptr;'),
        ('extern "C" const PsxMenuProvider *recomp_ui_psx_menu_provider(void)',
         '''extern "C" void enh_settings_provider_set_controller(int assigned, std::uint64_t id) {
    std::lock_guard<std::mutex> lk(rui_psx::lock());
    enh::settings::integration::bridge().preferred(assigned ? std::optional<std::uint64_t>(id) : std::nullopt);
}
extern "C" const PsxMenuProvider *recomp_ui_psx_menu_provider(void)'''),
        ('    recomp_runtime_ui_handle_input(g_ui, (RecompRuntimeUiInput)in, 1, 0);',
         '''    if (enh::settings::integration::bridge().legacy(in)) return;
    recomp_runtime_ui_handle_input(g_ui, (RecompRuntimeUiInput)in, 1, 0);'''),
    ]
    for old, new in pairs:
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
    print(f"E21 provider sources generated: {prepare(args.ui_root, args.out)}")
