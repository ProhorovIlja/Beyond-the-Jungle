"""One-shot hardware-keyed graphics calibration, no installation mutation.

Uses existing hardware_windows.ps1 output and manually captured PresentMon CSVs.
An inventory alone is not a GPU benchmark. All hardware and run reports stay local.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import re
import sys
import tomllib

from benchmark import read_capture
from graphics_profile import candidate, settings

MAX_JSON = 2 * 1024 * 1024
MAX_SETTINGS = 2 * 1024 * 1024
MAX_CSV = 256 * 1024 * 1024
MAX_BUILD = 2 * 1024 * 1024 * 1024
SCALES = (1, 2, 3, 4, 5, 6, 8)
HEX = re.compile(r"[0-9a-f]{64}")
BACKENDS = ("opengl", "vulkan")
ATTESTATIONS = ("visual_pass", "guest_speed_pass", "capability_pass",
                "effective_settings_pass", "clean_presentation_pass", "hud_pass",
                "coop_camera_pass")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def json_digest(data):
    return digest(json.dumps(data, sort_keys=True, separators=(",", ":"),
                             ensure_ascii=True, allow_nan=False).encode("ascii"))


def read_limited(path, limit):
    with Path(path).open("rb") as f:
        data = f.read(limit + 1)
    require(len(data) <= limit, "input exceeds size limit")
    return data


def load_json(path):
    def pairs(items):
        result = {}
        for k, v in items:
            require(k not in result, "duplicate JSON key")
            result[k] = v
        return result
    return json.loads(read_limited(path, MAX_JSON).decode("utf-8-sig"),
                      object_pairs_hook=pairs)


def string(value, label):
    require(isinstance(value, str) and 0 < len(value.strip()) <= 256
            and not any(ord(ch) < 32 for ch in value), f"invalid {label}")
    return value.strip()


def integer(value, lo, hi, label):
    require(type(value) is int and lo <= value <= hi, f"invalid {label}")
    return value


def boolean(value, label):
    require(type(value) is bool, f"invalid {label}")
    return value


def sha(value, label):
    require(isinstance(value, str) and HEX.fullmatch(value) is not None, f"invalid {label}")
    return value


def hardware_identity(report, selected_gpu):
    """Stable inventory fingerprint without hostname, serial, paths or account."""
    require(isinstance(report, dict) and type(report.get("schema")) is int
            and report["schema"] == 1, "unsupported hardware report")
    cpu, gpu = report.get("cpu"), report.get("gpu")
    require(isinstance(cpu, list) and 1 <= len(cpu) <= 64, "invalid CPU list")
    require(isinstance(gpu, list) and 1 <= len(gpu) <= 64, "invalid GPU list")
    ram = integer(report.get("ram_bytes"), 1, 2**64-1, "RAM bytes")
    cpus = []
    for c in cpu:
        require(isinstance(c, dict), "invalid CPU record")
        cores = integer(c.get("cores"), 1, 65536, "CPU cores")
        logical = integer(c.get("logical"), cores, 65536, "CPU threads")
        cpus.append({"model": string(c.get("model"), "CPU model"),
                     "cores": cores, "logical": logical})
    adapters = []
    for g in gpu:
        require(isinstance(g, dict), "invalid GPU record")
        adapters.append({"model": string(g.get("model"), "GPU model"),
                         "driver": string(g.get("driver"), "GPU driver")})
    selected = integer(selected_gpu, 0, len(adapters)-1, "GPU index")
    active = adapters[selected]
    # The legacy CIM inventory does not expose a unique adapter identifier.
    require(adapters.count(active) == 1, "ambiguous identical GPU records; qualify device in runtime first")
    return {"cpu": sorted(cpus, key=json_digest), "ram_bytes": ram,
            "gpu": sorted(adapters, key=json_digest), "selected_gpu": active}


def clean_candidate(original, renderer, scale):
    # These three [video] keys were verified in the exact pinned player-settings
    # parser. No changes to guest simulation rate, input, saves or other sections.
    changes = settings("performance", renderer, scale)
    changes.update(vsync="off", frame_generation=False, frame_interpolation=False)
    return candidate(original, changes)


def plan(report, context, original):
    require(isinstance(context, dict) and type(context.get("schema")) is int
            and context["schema"] == 1, "invalid qualification context")
    require(boolean(context.get("active_gpu_confirmed"), "active GPU confirmation"),
            "actual runtime adapter must be identified")
    hardware = hardware_identity(report, context.get("gpu_index"))
    build = sha(context.get("build_sha256"), "build hash")
    workload = string(context.get("workload"), "workload")
    width = integer(context.get("width"), 1, 32768, "actual output width")
    height = integer(context.get("height"), 1, 32768, "actual output height")
    target = integer(context.get("target_fps"), 1, 1000, "target FPS")
    refresh = context.get("refresh_hz")
    require(type(refresh) in (int, float) and math.isfinite(refresh)
            and 1 <= refresh <= 1000, "invalid actual display refresh")
    mode = context.get("display_mode")
    require(mode in ("windowed", "borderless", "exclusive"), "invalid display mode")
    coop = boolean(context.get("coop"), "co-op")
    hud = boolean(context.get("hud"), "HUD")
    backends = context.get("backends")
    require(isinstance(backends, list) and 1 <= len(backends) <= len(BACKENDS)
            and all(b in BACKENDS for b in backends)
            and len(set(backends)) == len(backends), "invalid tested-backend list")
    require(isinstance(original, str) and len(original.encode("utf-8")) <= MAX_SETTINGS,
            "invalid settings input")
    tomllib.loads(original)
    identity = {"hardware": hardware, "build_sha256": build, "workload": workload,
                "width": width, "height": height, "target_fps": target,
                "refresh_hz": float(refresh), "display_mode": mode,
                "coop": coop, "hud": hud, "settings_sha256": digest(original.encode("utf-8")),
                "profile": "clean-performance-v1"}
    identity_hash = json_digest(identity)
    variants = []
    for renderer in BACKENDS:
        if renderer not in backends:
            continue
        for scale in SCALES:
            config_hash = digest(clean_candidate(original, renderer, scale).encode("utf-8"))
            variants.append({"renderer": renderer, "scale": scale,
                             "candidate_sha256": config_hash})
    result = {"schema": 1, "identity": identity, "identity_sha256": identity_hash,
              "variants": variants}
    result["plan_sha256"] = json_digest(result)
    return result


def file_hash(path, limit=MAX_CSV):
    path = Path(path)
    require(path.is_file(), "input is not a file")
    before = path.stat()
    require(before.st_size <= limit, "file too large")
    h = hashlib.sha256()
    size = 0
    with path.open("rb") as f:
        while chunk := f.read(1024 * 1024):
            size += len(chunk)
            require(size <= limit, "file too large")
            h.update(chunk)
    after = path.stat()
    require(size == before.st_size == after.st_size
            and before.st_mtime_ns == after.st_mtime_ns
            and before.st_ino == after.st_ino, "file changed during read")
    return h.hexdigest()


def qualify(current_plan, evidence, directory):
    require(isinstance(evidence, dict) and type(evidence.get("schema")) is int
            and evidence["schema"] == 1, "invalid evidence schema")
    require(evidence.get("plan_sha256") == current_plan["plan_sha256"],
            "stale hardware, build, display, settings or calibration plan")
    configurations = evidence.get("configurations")
    require(isinstance(configurations, list) and
            1 <= len(configurations) <= len(current_plan["variants"]),
            "invalid configurations")
    known = {(v["renderer"], v["scale"]): v for v in current_plan["variants"]}
    identity = current_plan["identity"]
    target = 1000.0 / identity["target_fps"]
    root = Path(directory).resolve(strict=True)
    used_paths, used_hashes, used_variants = set(), set(), set()
    outcomes = []
    for config in configurations:
        require(isinstance(config, dict), "invalid configuration")
        renderer = config.get("renderer")
        require(isinstance(renderer, str), "invalid renderer")
        scale = integer(config.get("scale"), 1, 32, "scale")
        key = renderer, scale
        require(key in known and key not in used_variants, "unknown or duplicate variant")
        used_variants.add(key)
        expected = known[key]["candidate_sha256"]
        require(config.get("candidate_sha256") == expected, "configuration does not match candidate")
        for a in ATTESTATIONS:
            boolean(config.get(a), a)
        runs = config.get("runs")
        require(isinstance(runs, list) and 2 <= len(runs) <= 8, "two distinct captures required")
        metrics = []
        for run in runs:
            require(isinstance(run, dict), "invalid run")
            require(run.get("identity_sha256") == current_plan["identity_sha256"]
                    and run.get("candidate_sha256") == expected, "incomparable run")
            name = string(run.get("csv"), "capture path")
            require(not Path(name).is_absolute(), "capture must be relative")
            p = (root / name).resolve(strict=True)
            require(p.is_relative_to(root) and p not in used_paths, "reused/outside capture")
            actual = file_hash(p)
            require(actual == sha(run.get("csv_sha256"), "capture hash")
                    and actual not in used_hashes, "changed or duplicate capture content")
            used_paths.add(p)
            used_hashes.add(actual)
            metric = read_capture(p, integer(run.get("pid"), 1, 2**32-1, "PID"),
                                  string(run.get("swapchain"), "swapchain"))
            require(file_hash(p) == actual, "capture changed during analysis")
            require(all(math.isfinite(metric[k]) for k in ("mean_fps", "p95_ms", "p99_ms", "max_ms", "duration_s")), "invalid timing statistics")
            metrics.append(metric)
        p95 = max(m["p95_ms"] for m in metrics)
        p99 = max(m["p99_ms"] for m in metrics)
        required = ATTESTATIONS[:5] + (("hud_pass",) if identity["hud"] else ()) + (
            ("coop_camera_pass",) if identity["coop"] else ())
        failures = [a for a in required if not config[a]]
        if p95 > target or p99 > 1.25 * target:
            failures.append("frame_budget")
        outcomes.append({"renderer": renderer, "scale": scale, "candidate_sha256": expected,
                         "p95_ms": p95, "p99_ms": p99, "runs": metrics,
                         "failures": failures, "pass": not failures})
    eligible = [r for r in outcomes if r["pass"]]
    # Prefer the highest measured resolution, then more consistent pacing.
    best = min(eligible, key=lambda x: (-x["scale"], x["p99_ms"], x["p95_ms"],
                                        x["renderer"])) if eligible else None
    return {"schema": 1, "plan_sha256": current_plan["plan_sha256"],
            "identity_sha256": current_plan["identity_sha256"], "results": outcomes,
            "recommendation": {k: best[k] for k in ("renderer", "scale", "candidate_sha256")}
            if best else None, "status": "qualified" if best else "keep_existing"}


def write_new(path, data):
    # Exclusive creation; never replaces a user's existing file.
    with Path(path).open("xb") as f:
        f.write(data)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--hardware", required=True, type=Path)
    parser.add_argument("--context", required=True, type=Path)
    parser.add_argument("--settings", required=True, type=Path)
    parser.add_argument("--build", required=True, type=Path, help="existing local executable; read only")
    parser.add_argument("--evidence", type=Path)
    parser.add_argument("--candidate", type=Path)
    parser.add_argument("--variant-renderer", choices=BACKENDS)
    parser.add_argument("--variant-scale", type=int)
    parser.add_argument("--record-capture", type=Path, help="emit a run record, not a qualification")
    parser.add_argument("--capture-root", type=Path, help="directory where evidence JSON will reside")
    parser.add_argument("--tested-settings", type=Path, help="actual test candidate file")
    parser.add_argument("--pid", type=int)
    parser.add_argument("--swapchain")
    args = parser.parse_args(argv)
    try:
        # Keep exact bytes, including CRLF; do not silently normalize settings.
        original = read_limited(args.settings, MAX_SETTINGS).decode("utf-8")
        context = load_json(args.context)
        require(isinstance(context, dict), "invalid qualification context")
        actual_build = file_hash(args.build, MAX_BUILD)
        if "build_sha256" in context:
            require(context["build_sha256"] == actual_build, "selected executable differs from context")
        context["build_sha256"] = actual_build
        current = plan(load_json(args.hardware), context, original)
        capture_fields = (args.capture_root, args.tested_settings, args.pid, args.swapchain)
        if args.record_capture:
            require(not args.evidence and not args.candidate and all(v is not None for v in capture_fields),
                    "record mode needs capture root, tested settings, PID and swapchain, no evidence/output")
            v = next((v for v in current["variants"] if v["renderer"] == args.variant_renderer
                      and v["scale"] == args.variant_scale), None)
            require(v is not None, "test variant not in current plan")
            require(digest(read_limited(args.tested_settings, MAX_SETTINGS)) == v["candidate_sha256"],
                    "tested settings file differs from candidate")
            root = args.capture_root.resolve(strict=True)
            capture = args.record_capture.resolve(strict=True)
            require(root.is_dir() and capture.is_relative_to(root), "capture outside evidence directory")
            pid = integer(args.pid, 1, 2**32-1, "PID")
            swapchain = string(args.swapchain, "swapchain")
            hash_before = file_hash(capture)
            read_capture(capture, pid, swapchain)
            require(file_hash(capture) == hash_before, "capture changed during analysis")
            print(json.dumps({"csv": capture.relative_to(root).as_posix(), "pid": pid,
                              "swapchain": swapchain, "csv_sha256": hash_before,
                              "identity_sha256": current["identity_sha256"],
                              "candidate_sha256": v["candidate_sha256"]}, indent=2))
            return 0
        require(not any(v is not None for v in capture_fields), "capture arguments require record mode")
        if args.evidence:
            require(args.variant_renderer is None and args.variant_scale is None,
                    "cannot combine qualification and test variant modes")
            result = qualify(current, load_json(args.evidence), args.evidence.parent)
            rec = result["recommendation"]
            if args.candidate and rec:
                out = clean_candidate(original, rec["renderer"], rec["scale"]).encode("utf-8")
                require(digest(out) == rec["candidate_sha256"], "candidate changed")
                write_new(args.candidate, out)
            print(json.dumps(result, indent=2, allow_nan=False))
            return 0 if rec else 1
        if args.candidate or args.variant_renderer is not None or args.variant_scale is not None:
            require(args.candidate is not None, "test variant requires separate output")
            v = next((v for v in current["variants"] if v["renderer"] == args.variant_renderer
                      and v["scale"] == args.variant_scale), None)
            require(v is not None, "test variant not in current plan")
            data = clean_candidate(original, v["renderer"], v["scale"]).encode("utf-8")
            require(digest(data) == v["candidate_sha256"], "test variant changed")
            write_new(args.candidate, data)
            print(json.dumps({"status": "unqualified_test_candidate", **v}, indent=2))
            return 0
        print(json.dumps(current, indent=2, allow_nan=False))
        return 0
    except (OSError, ValueError, TypeError, KeyError, AttributeError, UnicodeError, OverflowError) as e:
        print(json.dumps({"error": str(e)}))
        return 2


if __name__ == "__main__":
    sys.exit(main())
