"""One-shot localhost TCP stream regression with two C++ child processes.
Test-only framing: NOT the shipping transport or its security layer.
"""
import os
from pathlib import Path
import shutil
import socket
import struct
import subprocess
import tempfile
import unittest

class LoopbackTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if os.name != 'posix':raise unittest.SkipTest('POSIX subprocess socket stdin test')
        cxx=shutil.which(os.environ.get('CXX','g++'))
        if not cxx:raise unittest.SkipTest('C++ compiler unavailable')
        cls.tmp=tempfile.TemporaryDirectory();cls.addClassCleanup(cls.tmp.cleanup)
        cls.probe=Path(cls.tmp.name)/'probe'
        subprocess.run([cxx,'-std=c++17','-Wall','-Wextra','-Wpedantic','-Werror',str(Path(__file__).with_name('session_sync_probe.cpp')),'-o',str(cls.probe)],check=True,timeout=60)
        raw=subprocess.check_output([str(cls.probe),'produce'],timeout=5);cls.frames=[]
        while raw:
            if len(raw)<4:raise AssertionError('short frame')
            n=struct.unpack('<I',raw[:4])[0]
            if len(raw)<n+4:raise AssertionError('short frame body')
            cls.frames.append(raw[:n+4]);raw=raw[n+4:]
        if len(cls.frames)!=4:raise AssertionError('expected four frames')
    def receive(self, data):
        with socket.socket(socket.AF_INET,socket.SOCK_STREAM) as listener:
            listener.bind(('127.0.0.1',0));listener.listen(1);listener.settimeout(3)
            with socket.create_connection(listener.getsockname(),timeout=3) as sender:
                connection,_=listener.accept()
                with connection:
                    p=subprocess.Popen([str(self.probe),'receive'],stdin=connection,stdout=subprocess.PIPE,stderr=subprocess.PIPE)
                    try:
                        # Send deliberately fragmented writes; TCP may coalesce them.
                        for k in range(0,len(data),7):sender.sendall(data[k:k+7])
                        sender.shutdown(socket.SHUT_WR)
                        out,err=p.communicate(timeout=5)
                    finally:
                        if p.poll() is None:p.kill();p.wait()
        return p.returncode,out.decode(),err.decode()
    def test_loss_duplicate_and_reorder(self):
        code,out,err=self.receive(self.frames[0]+self.frames[3]+self.frames[1]+self.frames[3]);self.assertEqual(code,0,err)
        self.assertEqual(out.strip(),'revision=4 score=1000 lives=7,7 accepted=2 stale=1 duplicate=1')
    def test_fresh_connection_snapshot_only(self):
        code,out,err=self.receive(self.frames[3]);self.assertEqual(code,0,err)
        self.assertEqual(out.strip(),'revision=4 score=1000 lives=7,7 accepted=1 stale=0 duplicate=0')
    def test_truncated_frame(self):
        code,_,_=self.receive(self.frames[0][:-1]);self.assertEqual(code,4)
    def test_oversized_length(self):
        code,_,_=self.receive(struct.pack('<I',1000000));self.assertEqual(code,4)
