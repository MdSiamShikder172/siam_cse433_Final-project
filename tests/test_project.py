"""Dependency-free integration tests with independent filter references."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class ProjectTests(unittest.TestCase):
    def test_project(self):
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)

            def run(name, *args, ok=True):
                p = subprocess.run([str(ROOT / name), *map(str, args)],
                                   cwd=work, capture_output=True, timeout=30)
                self.assertEqual(p.returncode == 0, ok, p.stderr.decode())
                return p

            for w, h in [(1, 1), (1, 5), (5, 1), (2, 2), (3, 3), (17, 11)]:
                src = [(k * 37 + 10) % 256 for k in range(w*h)]
                path = work / 'input.pgm'
                path.write_bytes(f'P5\r\n# comment\r\n{w} {h}\r\n255\r\n'.encode() + bytes(src))
                p = run('benchmark', path, 1)
                self.assertEqual(p.stdout.count(b'verify OK'), 12)
                expected = {'point_op': [min(255, v*110//100+10) for v in src],
                            'box_blur': src[:], 'sobel': src[:]}
                for y in range(1, h-1):
                    for x in range(1, w-1):
                        a,b,c,d,e,f,g,i,j = [src[yy*w+xx]
                            for yy in range(y-1,y+2) for xx in range(x-1,x+2)]
                        expected['box_blur'][y*w+x] = (a+b+c+d+e+f+g+i+j+4)//9
                        expected['sobel'][y*w+x] = min(255,
                            abs(-a-2*b-c+g+2*i+j)+abs(-a-2*d-g+c+2*f+j))
                for name, values in expected.items():
                    data = (work / f'out_{name}_{w}x{h}.pgm').read_bytes()
                    self.assertEqual(data.split(b'\n',3)[3], bytes(values))
            path.write_bytes(b'P5\n3 1\n15\n\x00\x07\x0f')
            run('benchmark', path, 1)
            self.assertEqual((work/'out_box_blur_3x1.pgm').read_bytes().split(b'\n',3)[3],
                             bytes([0,119,255]))
            for header in [b'P2\n1 1\n255\n\0', b'P5\n1x 1\n255\n\0',
                           b'P5\n999999999999999999999 1\n255\n\0',
                           b'P5\n1 1\n255\n', b'P5\n1 1\n15\n\xff']:
                path.write_bytes(header)
                run('benchmark', path, 1, ok=False)
            for arg in ['0','-1','abc','2x','999999999999999999999']:
                run('gen_image', arg, 2, 'x.pgm', ok=False)
                run('benchmark', path, arg, ok=False)
            run('gen_image', 17, 11, 'a.pgm', 42)
            run('gen_image', 17, 11, 'b.pgm', 42)
            self.assertEqual((work/'a.pgm').read_bytes(), (work/'b.pgm').read_bytes())
            (work/'results.csv').write_text('')
            run('benchmark', 'a.pgm', 1)
            self.assertEqual(len((work/'results.csv').read_text().splitlines()), 16)


if __name__ == '__main__':
    unittest.main()
