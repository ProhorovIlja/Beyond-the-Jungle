"""One-shot startup and disc recognition test for an installed setup host.

Runs only the upstream --help and --launcher-disc-check commands. Does not
request code generation, game boot, updates, or network play. Raw logs remain
in memory because they can contain private paths.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile

VERDICT = re.compile(
    r"(?m)^launcher-disc-check expected=(\S+) serial=(\S+) verdict=(\d+)"
    r" iso=(\d+) handoff=(\d+) crc_required=(\d+)(?:\s|$)"
)

def result_from_log(log: str, expected: str, returncode: int) -> dict:
    matches = VERDICT.findall(log)
    if len(matches) != 1:
        return {"recognized": False, "exit_code": returncode, "reason": "missing_or_ambiguous_verdict"}
    configured, serial, verdict, iso, handoff, crc = matches[0]
    return {
        "recognized": returncode == 0 and configured == expected and serial == expected
                        and verdict == "1" and iso == "1" and handoff == "0",
        "exit_code": returncode, "expected": configured, "serial": serial,
        "verdict": int(verdict), "iso": int(iso), "handoff": int(handoff),
        "crc_required": int(crc),
    }

def smoke(executable: Path, cue: Path, bios: Path, expected: str, timeout: int) -> dict:
    executable = executable.resolve(strict=True)
    cue = cue.resolve(strict=True)
    bios = bios.resolve(strict=True)
    if not all(p.is_file() for p in (executable, cue, bios)):
        raise ValueError("Inputs must be existing regular files")
    if not (1 <= timeout <= 120):
        raise ValueError("Timeout must be between 1 and 120 seconds")
    def invoke(args):
        return subprocess.run([str(executable), *args], cwd=executable.parent,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                              text=True, errors="replace", timeout=timeout, check=False)
    with tempfile.TemporaryDirectory(prefix="setup-smoke-") as directory:
        help_result = invoke(["--help"])
        help_ok = help_result.returncode == 0 and "--launcher-disc-check" in help_result.stdout
        if not help_ok:
            return {"status": "failed", "help_exit": help_result.returncode,
                    "reason": "launcher_disc_check_not_advertised"}
        probe = invoke(["--data-dir", directory, "--launcher-disc-check",
                        "--disc", str(cue), "--bios", str(bios)])
        outcome = result_from_log(probe.stdout, expected, probe.returncode)
        return {"status": "recognized" if outcome["recognized"] else "failed",
                "help_exit": help_result.returncode, "disc_check": outcome,
                "gameplay_tested": False, "code_generation_requested": False}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--executable", type=Path, required=True)
    parser.add_argument("--cue", type=Path, required=True)
    parser.add_argument("--bios", type=Path, required=True)
    parser.add_argument("--serial", required=True)
    parser.add_argument("--timeout", type=int, default=30)
    args = parser.parse_args()
    try:
        report = smoke(args.executable, args.cue, args.bios, args.serial, args.timeout)
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        print(json.dumps({"status": "error", "reason": type(error).__name__}))
        return 2
    print(json.dumps(report, indent=2))
    return 0 if report["status"] == "recognized" else 1

if __name__ == "__main__":
    raise SystemExit(main())
