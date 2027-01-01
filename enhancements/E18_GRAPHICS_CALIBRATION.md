# E18 — hardware-keyed graphics calibration (2027-01-01)

Base: runtime-settings, 086b2483ac32d414d54f6b5f1beb94a6f1faffec.
Independent graphics-calibration branch; no changes to main, Ember or original
installation. Builds on E02 benchmark and graphics_profile, no new dependency.

## Actual implementation
- Consumes the existing Windows hardware inventory (CPU model, physical/logical
  cores, RAM, GPU model and driver). Explicitly identifies the active device;
  rejects ambiguous identical adapters. Does not guess the active GPU from CIM
  display mode, or pretend 32-bit AdapterRAM is accurate. Actual output
  resolution, refresh rate, display mode, build, workload, target presentation FPS, HUD/co-op scenario,
  and confirmed available test backends are separate inputs.
- Canonical identity binds inventory, SHA-256 of local executable (CLI computes
  it), exact original settings bytes, and declared context. GPU list reordering
  does not alter identity. Any driver/build/resolution/settings/context change
  invalidates old results. No hostname/account/serial stored by model.
- Produces exact separate candidate files (OpenGL or Vulkan, 1/2/3/4/5/6/8x) for
  testing. Clean performance profile: disable VSync, frame generation,
  frame interpolation, post effects and dynamic resolution; no upscalers added.
  New [video] keys verified at the upstream player-settings parser pin.
  No original file overwritten. No unqualified preset called a recommendation.
- Generates run records from actual local CSV, explicit PID/swapchain and tested
  settings file digest. Rejects stale plans, copied/reused/modified captures,
  path escapes, invalid input and unconfirmed effective settings. Requires
  two independent captures per variant and explicit visual, game-speed,
  capability, effective-settings, clean-presentation and relevant HUD/co-op
  camera checks. Boundary: these observations are operator attestations, not
  automated verification of runtime behavior.
- Selects highest measured passing internal scale, then worst-run p99/p95;
  no renderer assumed faster. p95 <= target presentation interval, p99 <=
  125% of it. If nothing qualifies, keep current settings; no output candidate.
  No change to guest logic speed or frame cap; target refers to presents.
- CSV hashes checked before and after analysis; duplicate content across
  filenames is rejected. Capture path confined to evidence directory.
  Existing output never replaced. Data/outputs are private and not telemetry.

## Developer reproduction (Windows, no background services)
Use an authorized existing executable and settings file, Python 3.11+, and
manually capture a representative repeatable workload in a separate install.
Paths/data below are placeholders; the actual current active runtime adapter
must be identified rather than assuming CIM index zero. Do not copy these
example hardware or performance values as if measured.

From repo root (PowerShell):
```powershell
$Work = "C:\BTJ-Qualification"
$Build = "C:\BTJ-Existing\ACTUAL.exe"
$Settings = "C:\BTJ-Existing\settings.toml"
New-Item -ItemType Directory -Force $Work | Out-Null
& .\enhancements\hardware_windows.ps1 | Set-Content -Encoding UTF8 "$Work\hardware.json"
Get-Content "$Work\hardware.json"
```

Create context.json in the work folder using actual verified values:
```json
{
  "schema": 1,
  "active_gpu_confirmed": true,
  "gpu_index": 0,
  "workload": "actual-fixed-workload-id",
  "width": 1920,
  "height": 1080,
  "target_fps": 60,
  "refresh_hz": 144,
  "display_mode": "borderless",
  "coop": false,
  "hud": true,
  "backends": ["opengl"]
}
```
Only include Vulkan if the existing build can actually test it, and qualify
visual/guest/UI parity before recommendation. The build SHA is computed from
--build; optionally supply it in context to assert exact expected executable.

```powershell
$Common = @("--hardware", "$Work\hardware.json", "--context", "$Work\context.json", "--settings", $Settings, "--build", $Build)
python .\enhancements\graphics_calibration.py @Common | Set-Content -Encoding UTF8 "$Work\plan.json"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
python .\enhancements\graphics_calibration.py @Common --variant-renderer opengl --variant-scale 4 --candidate "$Work\trial-GL4.toml"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
```
Apply that exact trial explicitly in a separate test installation, not the
baseline settings file. Verify effective runtime overrides and repeat identical
workload independently. PresentMon 2.x can emit legacy metrics with
--v1_metrics; check the chosen release --help before running. Example manual
capture, after the test executable is running:
```powershell
$PresentMon = "C:\Tools\PresentMon.exe"
$GamePid = 1234 # replace with actual game process ID
& $PresentMon --process_id $GamePid --v1_metrics --timed 45 --terminate_after_timed --output_file "$Work\GL4-run1.csv"
```
Use a different output filename for the second capture. The actual swapchain ID
must come from the capture; do not assume the first swapchain is the game.
Record each run (example swapchain is a placeholder):
```powershell
$Swapchain = "0xREPLACE"
python .\enhancements\graphics_calibration.py @Common --variant-renderer opengl --variant-scale 4 --record-capture "$Work\GL4-run1.csv" --capture-root $Work --tested-settings "$Work\trial-GL4.toml" --pid $GamePid --swapchain $Swapchain | Set-Content -Encoding UTF8 "$Work\run1.json"
```
Build evidence.json from plan.json and at least two actual run records:
```json
{
  "schema": 1,
  "plan_sha256": "copy from plan.json",
  "configurations": [
    {
      "renderer": "opengl",
      "scale": 4,
      "candidate_sha256": "copy from matching plan variant",
      "visual_pass": false,
      "guest_speed_pass": false,
      "capability_pass": false,
      "effective_settings_pass": false,
      "clean_presentation_pass": false,
      "hud_pass": false,
      "coop_camera_pass": false,
      "runs": []
    }
  ]
}
```
Fill each relevant Boolean only after checking in the actual game; insert two
or more actual run record objects in runs. Repeat for other tested variants.
```powershell
python .\enhancements\graphics_calibration.py @Common --evidence "$Work\evidence.json" --candidate "$Work\recommended.toml"
```
Exit 0 = qualified (or plan/trial/record mode success), 1 = no passing preset,
2 = invalid input. No candidate produced for exit 1. No automatic application.
PresentMon present interval is not displayed framerate or simulation speed;
capture compatibility is still a gate, especially GL vs Vulkan and co-op.

## Research (reference only)
- Existing official player settings implementation, exact pin:
  https://github.com/RetroPortingToolKit/psxrecomp/blob/2bd04c41b43ff561c164bbf2810fd2eb58c5f570/recompiler/src/config_loader.cpp
  Player settings read frame_generation, vsync (off/immediate), frame_interpolation
  at lines 3494–3506 and write them at 3889–3896. Existing mod/CLI overrides
  may still win: verify actual effective state before recording.
- https://github.com/GameTechDev/PresentMon/blob/main/README-ConsoleApplication.md
  --v1_metrics, --process_id, --timed, --terminate_after_timed;
  MsBetweenPresents is a present-call interval, not display interval.
- https://learn.microsoft.com/en-us/windows/win32/cimwin32prov/win32-videocontroller
  AdapterRAM is uint32; not used.
- https://learn.microsoft.com/en-us/windows/win32/api/dxgi/ns-dxgi-dxgi_adapter_desc1
  DXGI supports SIZE_T memory and adapter LUID, a future native probe;
  no DXGI implementation or real VRAM budget measurement in this stage.

## Evidence and limits
25 new Python tests on synthetic captures, including full CLI plan/trial/record/
qualification path, stale driver/build/settings, duplicate bytes, no pass,
file integrity, unchanged source, and overwrite rejection. Existing benchmark
and graphics_profile implementation reused unchanged. No actual Windows
hardware, PresentMon run, game render, Vulkan device, online play or Windows
binary tested. Profile generation is a local developer-side tool, not yet
an in-game auto-preset action.
