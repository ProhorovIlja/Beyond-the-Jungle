"""One-shot shell regression tests; no retail assets or external network needed."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

HELPER = Path(__file__).resolve().parents[1] / "btj_network_mode.sh"


def configure(**values):
    env = {k: v for k, v in os.environ.items()
           if k not in ("BTJ_NETWORK_MODE", "BTJ_BUILD_MODE", "BTJ_LIBJUICE_ROOT")}
    env.update(values)
    result = subprocess.run(
        ["bash", "-c", 'set -e; source "$1"; btj_network_configure; printf "%s\\n" "${btj_network_args[@]}"', "bash", str(HELPER)],
        env=env, text=True, capture_output=True)
    return result.returncode, result.stdout.splitlines(), result.stderr


class NetworkModeTests(unittest.TestCase):
    def test_default_lan(self):
        rc, args, _ = configure()
        self.assertEqual(rc, 0)
        self.assertIn("-DRNET_ENABLE_ICE=OFF", args)
        self.assertIn("-DBTJ_EXPECT_ICE=OFF", args)

    def test_online(self):
        rc, args, _ = configure(BTJ_NETWORK_MODE="online", BTJ_BUILD_MODE="native-campaign-probe")
        self.assertEqual(rc, 0)
        self.assertEqual(args, ["-DRNET_ENABLE_ICE=ON", "-DBTJ_EXPECT_ICE=ON",
                                "-DRNET_ICE_BUNDLE_STATIC=ON", "-DRNET_ICE_FORCE_TURN=OFF"])

    def test_refuse_unknown_mode(self):
        self.assertEqual(configure(BTJ_NETWORK_MODE="public")[0], 2)

    def test_refuse_online_fixture_or_ordinary(self):
        for profile in ("ordinary", "native-campaign-boss-handoff", "native-integrated-recovery", "native-campaign-pickup-fixture"):
            with self.subTest(profile=profile):
                self.assertEqual(configure(BTJ_NETWORK_MODE="online", BTJ_BUILD_MODE=profile)[0], 2)

    def test_refuse_juice_in_lan(self):
        self.assertEqual(configure(BTJ_LIBJUICE_ROOT="/anything")[0], 2)

    def test_refuse_missing_juice(self):
        with tempfile.TemporaryDirectory() as d:
            rc, _, _ = configure(BTJ_NETWORK_MODE="online", BTJ_BUILD_MODE="native-campaign-probe", BTJ_LIBJUICE_ROOT=d)
            self.assertEqual(rc, 2)

    def test_preseed_local_path_with_spaces(self):
        with tempfile.TemporaryDirectory(prefix="juice source ") as d:
            p = Path(d)
            (p / "include/juice").mkdir(parents=True)
            (p / "CMakeLists.txt").touch()
            (p / "include/juice/juice.h").touch()
            rc, args, _ = configure(BTJ_NETWORK_MODE="online", BTJ_BUILD_MODE="native-campaign-probe", BTJ_LIBJUICE_ROOT=d)
            self.assertEqual(rc, 0)
            self.assertIn("-DRNET_LIBJUICE_ROOT=" + str(p.resolve()), args)


if __name__ == "__main__":
    unittest.main()
