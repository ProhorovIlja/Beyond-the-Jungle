import copy
import csv
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import tomllib
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from graphics_calibration import (ATTESTATIONS, clean_candidate, digest, file_hash,
                                  hardware_identity, plan, qualify, load_json)


class CalibrationTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.hw = {"schema": 1, "cpu": [{"model": "Test CPU", "cores": 8, "logical": 16}],
                   "ram_bytes": 64 * 1024**3, "gpu": [
                       {"model": "GPU A", "driver": "1.0", "width": 1920, "height": 1080},
                       {"model": "GPU B", "driver": "2.0", "width": None}],
                   "hostname": "excluded"}
        self.build = self.root/"fixture.exe"
        self.build.write_bytes(b"synthetic executable fixture; not runnable")
        self.ctx = {"schema": 1, "active_gpu_confirmed": True, "gpu_index": 0,
                    "build_sha256": file_hash(self.build), "workload": "scene fixture", "width": 1920,
                    "height": 1080, "target_fps": 60, "refresh_hz": 144,
                    "display_mode": "borderless", "coop": True, "hud": True,
                    "backends": ["opengl", "vulkan"]}
        self.original = '[video]\r\nrenderer="opengl"\r\nvsync="on"\r\nframe_generation=true\r\n[audio]\r\nvolume=50\r\n'
        self.plan = plan(self.hw, self.ctx, self.original)
        self.n = 0

    def capture(self, config, interval):
        self.n += 1
        path = self.root / f'capture-{self.n}.csv'
        with path.open('w', newline='') as f:
            w = csv.writer(f)
            w.writerow(['ProcessID','SwapChainAddress','MsBetweenPresents'])
            for i in range(800):
                w.writerow([self.n,'0xaa',interval])
                w.writerow([999,'0xbb',500])
        return {"csv": path.name, "pid": self.n, "swapchain": "0xaa",
                "csv_sha256": file_hash(path), "identity_sha256": self.plan["identity_sha256"],
                "candidate_sha256": config["candidate_sha256"]}

    def config(self, renderer, scale, a=10, b=11):
        config = dict(next(v for v in self.plan["variants"] if v["renderer"] == renderer and v["scale"] == scale))
        config.update({k: True for k in ATTESTATIONS})
        config["runs"] = [self.capture(config, a), self.capture(config, b)]
        return config

    def evidence(self,*configs):
        return {"schema": 1, "plan_sha256": self.plan["plan_sha256"], "configurations": list(configs)}

    def test_inventory_privacy(self):
        h = hardware_identity(self.hw,0)
        self.assertEqual(h["selected_gpu"]["model"],"GPU A")
        self.assertNotIn("hostname", h)
        self.assertEqual(h["ram_bytes"],64*1024**3)
        self.assertNotIn("width", h["selected_gpu"])

    def test_inventory_order(self):
        h=copy.deepcopy(self.hw);h["gpu"].reverse()
        self.assertEqual(hardware_identity(h,1),hardware_identity(self.hw,0))

    def test_ambiguous_gpu(self):
        h=copy.deepcopy(self.hw);h["gpu"].append(h["gpu"][0])
        with self.assertRaises(ValueError):hardware_identity(h,0)

    def test_invalid_cpu(self):
        h=copy.deepcopy(self.hw);h["cpu"][0]["logical"]=1
        with self.assertRaises(ValueError):hardware_identity(h,0)

    def test_inventory_only_not_recommendation(self):
        self.assertEqual(len(self.plan["variants"]),14)
        self.assertNotIn("recommendation",self.plan)

    def test_no_gpu_confirm(self):
        c=dict(self.ctx,active_gpu_confirmed=False)
        with self.assertRaises(ValueError):plan(self.hw,c,self.original)

    def test_invalid_display_context(self):
        for change in ({"refresh_hz":0},{"refresh_hz":float("nan")},{"display_mode":"unknown"}):
            with self.subTest(change=change):
                with self.assertRaises(ValueError):plan(self.hw,dict(self.ctx,**change),self.original)

    def test_candidate_exact_and_clean(self):
        out=clean_candidate(self.original,"vulkan",8)
        d=tomllib.loads(out)
        self.assertEqual(d["video"]["vsync"],"off")
        self.assertIs(d["video"]["frame_generation"],False)
        self.assertIs(d["video"]["frame_interpolation"],False)
        self.assertIs(d["video"]["dynamic_resolution"],False)
        self.assertEqual(d["video"]["internal_resolution"],"8x")
        self.assertEqual(d["audio"]["volume"],50)
        self.assertEqual(digest(out.encode()),self.plan["variants"][-1]["candidate_sha256"])
        self.assertNotIn("\n",out.replace("\r\n",""))

    def test_select_measured(self):
        a,b=self.config("opengl",4),self.config("vulkan",8,8,9)
        r=qualify(self.plan,self.evidence(a,b),self.root)
        self.assertEqual(r["recommendation"]["renderer"],"vulkan")
        self.assertEqual(r["recommendation"]["scale"],8)
        self.assertEqual(r["results"][0]["runs"][0]["frames"],680)

    def test_second_run_slow(self):
        a,b=self.config("opengl",4),self.config("vulkan",8,8,24)
        self.assertEqual(qualify(self.plan,self.evidence(a,b),self.root)["recommendation"]["renderer"],"opengl")

    def test_backend_tie(self):
        a,b=self.config("opengl",4,12,13),self.config("vulkan",4,9,10)
        self.assertEqual(qualify(self.plan,self.evidence(a,b),self.root)["recommendation"]["renderer"],"vulkan")

    def test_each_gate(self):
        for gate in ATTESTATIONS:
            with self.subTest(gate=gate):
                a=self.config("vulkan",8);a[gate]=False
                r=qualify(self.plan,self.evidence(a),self.root)
                self.assertIsNone(r["recommendation"])
                self.assertEqual(r["status"],"keep_existing")
                self.assertIn(gate,r["results"][0]["failures"])

    def test_stale_hardware_and_settings(self):
        evidence=self.evidence(self.config("opengl",4))
        for change in ({"width":1280},{"hud":False},{"coop":False},{"target_fps":120},
                       {"build_sha256":"b"*64},{"gpu_index":1},{"workload":"other"},
                       {"refresh_hz":60},{"display_mode":"windowed"}):
            with self.subTest(change=change):
                c=dict(self.ctx,**change)
                with self.assertRaises(ValueError):qualify(plan(self.hw,c,self.original),evidence,self.root)
        h=copy.deepcopy(self.hw);h["gpu"][0]["driver"]="new"
        with self.assertRaises(ValueError):qualify(plan(h,self.ctx,self.original),evidence,self.root)
        with self.assertRaises(ValueError):qualify(plan(self.hw,self.ctx,self.original+"#changed\r\n"),evidence,self.root)

    def test_identical_copied_capture(self):
        a=self.config("opengl",4)
        one,two=a["runs"];target=self.root/two["csv"];target.write_bytes((self.root/one["csv"]).read_bytes())
        two["csv_sha256"]=file_hash(target);two["pid"]=one["pid"]
        with self.assertRaisesRegex(ValueError,"duplicate capture"):qualify(self.plan,self.evidence(a),self.root)

    def test_capture_changes(self):
        a=self.config("opengl",4);p=self.root/a["runs"][0]["csv"];p.write_bytes(p.read_bytes()+b"\n")
        with self.assertRaisesRegex(ValueError,"changed or duplicate"):qualify(self.plan,self.evidence(a),self.root)

    def test_tampered_config_hash(self):
        a=self.config("opengl",4);a["candidate_sha256"]="0"*64
        with self.assertRaises(ValueError):qualify(self.plan,self.evidence(a),self.root)

    def test_tampered_run_identity(self):
        a=self.config("opengl",4);a["runs"][0]["identity_sha256"]="0"*64
        with self.assertRaises(ValueError):qualify(self.plan,self.evidence(a),self.root)

    def test_missing_attestation(self):
        a=self.config("opengl",4);del a["effective_settings_pass"]
        with self.assertRaises(ValueError):qualify(self.plan,self.evidence(a),self.root)

    def test_unknown_variant(self):
        a=self.config("opengl",4);a["scale"]=32
        with self.assertRaises(ValueError):qualify(self.plan,self.evidence(a),self.root)

    def test_path_escape(self):
        a=self.config("opengl",4)
        with tempfile.TemporaryDirectory() as external:
            p=Path(external)/"outside.csv";p.write_text("test")
            a["runs"][0]["csv"]=str(p)
            with self.assertRaises(ValueError):qualify(self.plan,self.evidence(a),self.root)

    def test_duplicate_json_keys(self):
        p=self.root/"bad.json";p.write_text('{"schema": 1, "schema": 2}')
        with self.assertRaises(ValueError):load_json(p)

    def cli(self, *args):
        return subprocess.run([sys.executable,str(Path(__file__).resolve().parents[1]/"graphics_calibration.py"),
                               "--hardware",str(self.root/"hw.json"),"--context",str(self.root/"ctx.json"),
                               "--settings",str(self.root/"settings.toml"),"--build",str(self.build),*map(str,args)],
                              capture_output=True,text=True)

    def test_cli_plan_candidate_and_refuse_overwrite(self):
        (self.root/"hw.json").write_text(json.dumps(self.hw));(self.root/"ctx.json").write_text(json.dumps(self.ctx))
        settings_path=self.root/"settings.toml";settings_path.write_bytes(self.original.encode())
        r=self.cli();self.assertEqual(r.returncode,0,r.stdout+r.stderr);self.assertEqual(json.loads(r.stdout),self.plan)
        trial=self.root/"trial.toml"
        r=self.cli("--candidate",trial,"--variant-renderer","vulkan","--variant-scale",8)
        self.assertEqual(r.returncode,0,r.stdout);self.assertEqual(json.loads(r.stdout)["status"],"unqualified_test_candidate")
        e=self.root/"evidence.json";e.write_text(json.dumps(self.evidence(self.config("opengl",4))))
        out=self.root/"candidate.toml";r=self.cli("--evidence",e,"--candidate",out)
        self.assertEqual(r.returncode,0,r.stdout);self.assertEqual(tomllib.loads(out.read_text())["video"]["internal_resolution"],"4x")
        prev=out.read_bytes();self.assertEqual(self.cli("--evidence",e,"--candidate",out).returncode,2)
        self.assertEqual(out.read_bytes(),prev);self.assertEqual(settings_path.read_bytes(),self.original.encode())

    def test_cli_record_capture(self):
        (self.root/"hw.json").write_text(json.dumps(self.hw));(self.root/"ctx.json").write_text(json.dumps(self.ctx))
        (self.root/"settings.toml").write_bytes(self.original.encode())
        c=self.config("opengl",4);run=c["runs"][0]
        trial=self.root/"trial.toml"
        trial.write_bytes(clean_candidate(self.original,"opengl",4).encode())
        args=["--record-capture",self.root/run["csv"],"--capture-root",self.root,
              "--tested-settings",trial,"--pid",run["pid"],"--swapchain",run["swapchain"],
              "--variant-renderer","opengl","--variant-scale",4]
        r=self.cli(*args);self.assertEqual(r.returncode,0,r.stdout+r.stderr)
        self.assertEqual(json.loads(r.stdout),run)
        trial.write_bytes(b"changed")
        self.assertEqual(self.cli(*args).returncode,2)

    def test_cli_build_mismatch(self):
        (self.root/"hw.json").write_text(json.dumps(self.hw));(self.root/"ctx.json").write_text(json.dumps(self.ctx))
        (self.root/"settings.toml").write_bytes(self.original.encode())
        self.build.write_bytes(b"changed")
        r=self.cli();self.assertEqual(r.returncode,2,r.stdout)
        self.assertIn("executable differs",r.stdout)

    def test_cli_no_pass_writes_nothing(self):
        (self.root/"hw.json").write_text(json.dumps(self.hw));(self.root/"ctx.json").write_text(json.dumps(self.ctx))
        (self.root/"settings.toml").write_bytes(self.original.encode())
        e=self.root/"evidence.json";e.write_text(json.dumps(self.evidence(self.config("vulkan",8,40,40))))
        out=self.root/"none.toml";r=self.cli("--evidence",e,"--candidate",out)
        self.assertEqual(r.returncode,1,r.stdout);self.assertFalse(out.exists())


if __name__=="__main__":
    unittest.main()
