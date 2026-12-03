"""MPI integration tests: row strips + halo exchange must match sequential.

Skipped automatically when mpirun / benchmark_mpi are not available.
"""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
MPIRUN = shutil.which("mpirun")


@unittest.skipUnless(MPIRUN and (ROOT / "benchmark_mpi").exists(),
                     "mpirun or benchmark_mpi not available (run: make mpi)")
class MpiTests(unittest.TestCase):
    def test_mpi_matches_sequential(self):
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            w, h = 32, 24
            pixels = bytes((k * 37 + 10) % 256 for k in range(w * h))
            (work / "tiny.pgm").write_bytes(
                f"P5\n{w} {h}\n255\n".encode() + pixels)

            seq = subprocess.run([str(ROOT / "benchmark"), "tiny.pgm", "1"],
                                 cwd=work, capture_output=True, timeout=60)
            self.assertEqual(seq.returncode, 0, seq.stderr.decode())

            for ranks in (1, 2, 4):
                p = subprocess.run(
                    [MPIRUN, "-np", str(ranks), str(ROOT / "benchmark_mpi"),
                     "tiny.pgm", "1"],
                    cwd=work, capture_output=True, timeout=60)
                self.assertEqual(p.returncode, 0, p.stderr.decode())
                self.assertEqual(p.stdout.count(b"verify OK"), 3)

                for name in ("point_op", "box_blur", "sobel"):
                    expected = (work / f"out_{name}_{w}x{h}.pgm").read_bytes()
                    actual = (work / f"mpi_out_{name}_{w}x{h}.pgm").read_bytes()
                    self.assertEqual(actual, expected,
                                     f"{name} differs with {ranks} ranks")


if __name__ == "__main__":
    unittest.main()
