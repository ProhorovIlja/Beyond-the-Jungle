import csv
from pathlib import Path
import tempfile
import unittest
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from benchmark import evaluate,read_capture

class BenchmarkTests(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.addCleanup(self.tmp.cleanup);self.root=Path(self.tmp.name)
        self.i=0
    def capture(self,ms,invalid=False):
        self.i+=1;p=self.root/f'{self.i}.csv'
        with p.open('w',newline='') as f:
            w=csv.writer(f);w.writerow(['ProcessID','SwapChainAddress','MsBetweenPresents'])
            for i in range(800):
                w.writerow([1,'0xAA','bad' if invalid and i==150 else ms]);w.writerow([2,'0xAA',300]);w.writerow([1,'0xBB',300])
        return {'csv':p.name,'pid':1,'swapchain':'0xaa','workload_identity':'same'}
    def config(self,renderer,scale,a,b):
        return {'renderer':renderer,'scale':scale,'visual_pass':True,'capability_pass':True,'coop_camera_pass':True,'guest_speed_pass':True,'runs':[self.capture(a),self.capture(b)]}
    def manifest(self,*configs):return {'schema':1,'target_fps':60,'coop':False,'workload_identity':'same','configurations':list(configs)}
    def test_select(self):
        a=self.config('opengl',4,10,11);b=self.config('vulkan',8,8,9)
        result=evaluate(self.manifest(a,b),self.root);self.assertEqual(result['recommendation'],{'renderer':'vulkan','scale':8});self.assertEqual(result['results'][0]['runs'][0]['frames'],680)
    def test_worst_run(self):
        a=self.config('opengl',4,10,11);b=self.config('vulkan',8,8,30)
        self.assertEqual(evaluate(self.manifest(a,b),self.root)['recommendation']['renderer'],'opengl')
    def test_camera(self):
        a=self.config('vulkan',8,8,9);a['coop_camera_pass']=False;m=self.manifest(a);m['coop']=True;self.assertIsNone(evaluate(m,self.root)['recommendation'])
    def test_guest_speed(self):
        a=self.config('opengl',4,10,11);a['guest_speed_pass']=False;self.assertIsNone(evaluate(self.manifest(a),self.root)['recommendation'])
    def test_reuse(self):
        a=self.config('opengl',4,10,11);a['runs'][1]=a['runs'][0]
        with self.assertRaises(ValueError):evaluate(self.manifest(a),self.root)
    def test_mismatch(self):
        a=self.config('opengl',4,10,11);a['runs'][1]['workload_identity']='different'
        with self.assertRaises(ValueError):evaluate(self.manifest(a),self.root)
    def test_bad_values(self):
        p=self.capture(10,True)
        with self.assertRaises(ValueError):read_capture(self.root/p['csv'],1,'0xaa')
    def test_missing_swapchain(self):
        p=self.capture(10)
        with self.assertRaises(ValueError):read_capture(self.root/p['csv'],1,'0xcc')
    def test_cli_candidate(self):
        import json,subprocess,tomllib
        m=self.manifest(self.config('opengl',4,10,11));m['candidate_profile']='performance'
        manifest=self.root/'manifest.json';manifest.write_text(json.dumps(m));original=self.root/'settings.toml'
        original.write_text('[video]\nrenderer="opengl"\n[audio]\nvolume=50\n');output=self.root/'candidate.toml'
        command=[sys.executable,str(Path(__file__).resolve().parents[1]/'benchmark.py'),str(manifest),'--settings',str(original),'--candidate',str(output)]
        r=subprocess.run(command,capture_output=True,text=True);self.assertEqual(r.returncode,0,r.stdout+r.stderr);self.assertEqual(json.loads(r.stdout)['recommendation']['scale'],4)
        self.assertEqual(tomllib.loads(output.read_text())['audio']['volume'],50);self.assertNotIn('internal_resolution',original.read_text())
        previous=output.read_bytes();self.assertEqual(subprocess.run(command,capture_output=True).returncode,2);self.assertEqual(output.read_bytes(),previous)
    def test_bad_visual(self):
        a=self.config('opengl',4,10,11);a['visual_pass']=False
        self.assertIsNone(evaluate(self.manifest(a),self.root)['recommendation'])
