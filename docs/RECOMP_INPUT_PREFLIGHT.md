# Disc input preflight

This project provides a read-only integrity check for a single-track raw CD
image or a set of numbered byte fragments. It does not generate executable
code or write disc contents. It does not establish that a game will boot.

## References checked 2026-12-29

- External setup-kit [README](https://github.com/alexbeavs-ps1-ports/pitfall-3d-beyond-the-jungle-recomp/blob/main/README.md)
  (blob 1fb511ffe5cd6591de95495aa0102fb181cbc8cf): version 0.1.1; records
  no playtesting. Requires locally supplied disc and retail BIOS.
- [License](https://github.com/alexbeavs-ps1-ports/pitfall-3d-beyond-the-jungle-recomp/blob/main/LICENSE)
  (blob 418ab440520a507cb057970b68e6f1955135c1a1): PolyForm Noncommercial 1.0.0.
- [Third-party notices](https://github.com/alexbeavs-ps1-ports/pitfall-3d-beyond-the-jungle-recomp/blob/main/THIRD_PARTY_NOTICES.md)
  (blob d350a1fb640532369167b205d6ae35840b146f95): notes that the framework
  has a noncommercial license and the launcher is MIT. The kit's license
  does not extend to retail game data or firmware.
- [game.toml](https://github.com/alexbeavs-ps1-ports/pitfall-3d-beyond-the-jungle-recomp/blob/main/game.toml)
  (blob 702c90f7ff55ec37da3f01d36a9ba21c85e7ece4): input size and legacy
  hashes. The disc SHA-256 below comes from the earlier project verification.
- [CMakeLists.txt](https://github.com/alexbeavs-ps1-ports/pitfall-3d-beyond-the-jungle-recomp/blob/main/CMakeLists.txt)
  (blob c5558a0c4b3b8c1ffd615a66237742f8550c1304): requires the framework
  submodule, configures a one-player offline target. Framework/UI revisions
  listed in the README are b55dd4415 and cba15e9, respectively.

No external code, disc data, BIOS or extracted assets were imported into
this repository in this development pass.

## Windows PowerShell verification

From the repository root, place your locally supplied CUE, numbered parts and
BIOS in a private folder called `inputs`. The folder is gitignored. Python
3.10+ is required. Execute:

```powershell
$InputDir = Join-Path (Get-Location) 'inputs'
python .\tools\disc_preflight.py --cue (Join-Path $InputDir 'Pitfall 3D - Beyond the Jungle (USA).cue') --expected-bytes 549601248 --expected-sha256 fbe948f0377674b9b2322b5679674d5d13ce36fc7a33738843bafdb63aeebc25 --parts (Join-Path $InputDir 'pitfall-usa.part001') (Join-Path $InputDir 'pitfall-usa.part002') (Join-Path $InputDir 'pitfall-usa.part003') --bios (Join-Path $InputDir 'SCPH1001.BIN') --bios-sha256 71af94d1e47a68c11e8fdb9f8368040601514a42a5a399cda48c7d3bff1e99d3
if ($LASTEXITCODE -ne 0) { throw 'Input preflight failed' }
python -m unittest discover -s tools -p test_disc_preflight.py -v
if ($LASTEXITCODE -ne 0) { throw 'Preflight regression failed' }
```

For a complete BIN instead of fragments, put the BIN named in the CUE beside
the CUE and omit the entire `--parts` argument. The checker deliberately
rejects multi-track layouts and nonzero INDEX offsets. It emits only metadata;
it does not concatenate parts, extract files or change the inputs. A verified
result is evidence of input identity, not of gameplay or engine compatibility.

## Read-only filesystem inventory without concatenation

In the same private input folder, run this from the repository root:

```powershell
$InputDir = Join-Path (Get-Location) 'inputs'
python .\tools\disc_audit.py --parts (Join-Path $InputDir 'pitfall-usa.part001') (Join-Path $InputDir 'pitfall-usa.part002') (Join-Path $InputDir 'pitfall-usa.part003')
if ($LASTEXITCODE -ne 0) { throw 'Disc inventory failed' }
python -m unittest discover -s tools -p test_raw_disc.py -v
if ($LASTEXITCODE -ne 0) { throw 'Raw disc regression failed' }
```

The audit returns only file records and boot-header metadata; keep the output private. It is not a full verification of all file payloads, XA audio, gameplay or executable logic. Input files are never modified.

## Native raw sector integrity scan

The standalone C++17 scanner checks sector sync, Mode 2 marker, duplicated
subheader, and the stored error-detection code (EDC) of each Form 1 or Form 2
sector. It streams the supplied parts directly. Form 2 sectors with an absent
EDC are reported as partial coverage rather than verified. It does not check
ECC parity, recreate missing sectors, extract media, or run game code.
Use the input preflight first to verify the correct part ordering and identity.

Windows PowerShell, from the repository root, with a GCC-compatible C++17
compiler (for example g++) on PATH:

```powershell
$InputDir = Join-Path (Get-Location) 'inputs'
$BuildDir = Join-Path (Get-Location) 'build'
New-Item -ItemType Directory -Force $BuildDir | Out-Null
$Scanner = Join-Path $BuildDir 'raw_sector_scan.exe'
g++ -std=c++17 -O3 -Wall -Wextra -Wpedantic -Werror .\tools\raw_sector_scan.cpp -o $Scanner
if ($LASTEXITCODE -ne 0) { throw 'Scanner compilation failed' }
& $Scanner (Join-Path $InputDir 'pitfall-usa.part001') (Join-Path $InputDir 'pitfall-usa.part002') (Join-Path $InputDir 'pitfall-usa.part003')
if ($LASTEXITCODE -ne 0) { throw 'Sector scan failed' }
$env:CXX = 'g++'
python -m unittest discover -s tools -p test_raw_sector_scan.py -v
if ($LASTEXITCODE -ne 0) { throw 'Sector regression failed' }
```

Linux/GCC execution was verified; the Windows instructions were not run in this pass.

## Upstream setup host v0.1.2 — actual startup verification

Release metadata retrieved directly from the [upstream GitHub release API](https://api.github.com/repos/alexbeavs-ps1-ports/pitfall-3d-beyond-the-jungle-recomp/releases/latest) on 2026-12-29. Both official setup packages downloaded and matched their advertised SHA-256:

- [Windows x64](https://github.com/alexbeavs-ps1-ports/pitfall-3d-beyond-the-jungle-recomp/releases/download/v0.1.2/pitfall-3d-beyond-the-jungle-0.1.2-windows-x64.zip): 48232114 bytes, `6491c8458bc36fa6c7ca74b5171cc11b2dc0e46e4815ea9afd28d1815f8b3ef2`; unzip integrity passed; no Windows execution performed.
- [Linux x64](https://github.com/alexbeavs-ps1-ports/pitfall-3d-beyond-the-jungle-recomp/releases/download/v0.1.2/pitfall-3d-beyond-the-jungle-0.1.2-linux-x64.zip): 45300562 bytes, `b5bb06e9c4489047df017716e155df8d415a4d8fd448ec515decbbbb261ce3d0`; extracted and executed --help and --launcher-disc-check, both exit 0. Disc recognition returned expected=SLUS-00254 serial=SLUS-00254 verdict=1 iso=1 handoff=0 crc_required=0. This verifies recognition, not CRC validation or BIOS boot.

The release package lists framework pins psxrecomp 2bd04c41b43ff561c164bbf2810fd2eb58c5f570, recomp-ui 11918821052db9d29f741cddce8f70ac43fe5731, recomp-net 7a4d330ecf995b881d167234da3c0b01675fd512 and retcomm-rbengine 28a2a472986a7d692d0378a22e756b0936413507. CMake configuration still disables netplay and specifies MAX_PLAYERS 1. No source was imported, native retail code generated or gameplay launched.

For Windows, extract the official setup package to a writable private folder named `setup-kit` at repository root; place the complete user-supplied BIN/CUE and BIOS in the gitignored `inputs` folder. This is a one-shot recognition test only:

```powershell
$Setup = Join-Path (Get-Location) 'setup-kit'
$Inputs = Join-Path (Get-Location) 'inputs'
python .\tools\setup_smoke.py --executable (Join-Path $Setup 'pitfall_3d_beyond_the_jungle.exe') --cue (Join-Path $Inputs 'Pitfall 3D - Beyond the Jungle (USA).cue') --bios (Join-Path $Inputs 'SCPH1001.BIN') --serial SLUS-00254
if ($LASTEXITCODE -ne 0) { throw 'Setup disc recognition failed' }
```

Run against a trusted extracted official setup package only. The wrapper uses a temporary data directory, suppresses raw logs that could contain local paths, and does not request code generation or game launch. The setup program may still write its own files beside the executable; use a separate test copy.
