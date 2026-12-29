# Native PC builds

This is the original Traversal Lab prototype, not a reconstruction of a retail
game. No disc data, proprietary game assets, or soundtrack are needed to build.

## Requirements

- Godot **4.8 stable**, standard (non-.NET) editor, x86-64.
- Matching 4.8 stable export templates for standalone Windows and Linux builds.
- Python 3.11+ for the on-demand build utility.

Get the editor and templates from [Godot's official downloads](https://godotengine.org/download/archive/).
The [4.8 export-template archive](https://downloads.godotengine.org/?flavor=stable&platform=templates&slug=export_templates.tpz&version=4.8)
can be installed in the editor through Editor > Manage Export Templates.
For pack-only builds the editor is sufficient; export templates are not required.

## Build from the repository root

Windows PowerShell:

```powershell
py -3 traversal-lab/tools/build.py --godot "C:\Godot\Godot_v4.8-stable_win64.exe" --target windows --verify
```

Linux:

```sh
python3 traversal-lab/tools/build.py --target linux --verify
```

Both desktop packages:

```sh
python3 traversal-lab/tools/build.py --target all --verify
```

Optional data pack or QA pack (which contains the separate integration test scripts):

```sh
python3 traversal-lab/tools/build.py --target pack --verify
python3 traversal-lab/tools/build.py --target qa-pack --verify
```

Packages are written to `traversal-lab/dist/`; use `--output PATH` for another
location. Existing archives are preserved unless `--overwrite` is supplied.
The utility exports into a temporary staging folder, checks architecture and
embedded PCK headers, generates engine notices and SHA-256 checksums, and
verifies the ZIP CRCs before publishing the archive.

With `--verify`, a native executable runs the five gameplay smoke tests when
the build host matches its architecture and operating system. On a foreign
host the tool extracts and exercises the exact embedded game pack using the
local editor runtime instead; this does not verify execution of the foreign
executable itself. QA Pack additionally executes the four frontend, save,
transition and audio integration suites.

## Run

Extract the ZIP and open `TraversalLab.exe` on Windows or
`TraversalLab.x86_64` on Linux. No editor or emulator is required for exported
game executables. Windows output is unsigned and uses the template's default
application resources. Display and audio/controller hardware require a
real-machine test.

For editor-only PCKs, extract and use:

```sh
godot --main-pack TraversalLab.pck
```

Engine attribution and third-party notices are generated from the matching
editor's embedded license information and included in each package. Local
player settings, save files and imported audio are never included in exports.
No build job is scheduled or run in the background.

References: [Godot command line](https://docs.godotengine.org/en/stable/tutorials/editor/command_line_tutorial.html),
[exporting projects](https://docs.godotengine.org/en/stable/tutorials/export/exporting_projects.html),
[license attribution](https://docs.godotengine.org/en/stable/about/complying_with_licenses.html).
