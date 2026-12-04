from pathlib import Path
import ctypes
import math
import os
import random
import subprocess
import time

root = Path(__file__).resolve().parents[1]
suffix = '.exe' if os.name == 'nt' else ''


def run(program, text, cwd=root):
    return subprocess.run([str(root / (program + suffix))], input=text,
                          text=True, capture_output=True, cwd=cwd, timeout=15)


def expected_conversion(x, base):
    negative = x < 0
    x = abs(x)
    digits = ''
    while True:
        digits = str(x % base) + digits
        x //= base
        if x == 0:
            break
    return ('-' if negative else '') + digits


for program, expected in [('program1', 'basic_expected_1.txt'),
                          ('program1_alt', 'basic_expected_2.txt')]:
    result = run(program, (root / 'tests/basic.txt').read_text())
    assert result.returncode == 0, result.stderr
    assert result.stdout == (root / 'tests' / expected).read_text()
    print('PASS', program)

result = run('program2', (root / 'tests/basic.txt').read_text())
assert result.returncode == 0, result.stderr
assert result.stdout == 'Library: 1\n' + (root / 'tests/basic_expected_1.txt').read_text()
print('PASS runtime loading')

rng = random.Random(20)
for implementation, base in [(1, 2), (2, 3)]:
    library = ctypes.CDLL(str(root / f'libimpl{implementation}.so'), use_errno=True)
    library.prime_count.argtypes = [ctypes.c_int, ctypes.c_int]
    library.prime_count.restype = ctypes.c_int
    library.convert.argtypes = [ctypes.c_int]
    library.convert.restype = ctypes.c_char_p
    for a, b in [(1, 1), (2, 2), (4, 4), (1, 1000)] + [
            (a, a + rng.randint(0, 100)) for a in range(1, 200, 3)]:
        expected = sum(n >= 2 and all(n % d for d in range(2, math.isqrt(n) + 1))
                       for n in range(a, b + 1))
        assert library.prime_count(a, b) == expected, (implementation, a, b)
    for x in [0, 1, -1, 2**31 - 1, -2**31] + [rng.randint(-100000, 100000) for _ in range(100)]:
        assert library.convert(x).decode() == expected_conversion(x, base), x
    for a, b in [(0, 10), (-5, 5), (10, 2)]:
        assert library.prime_count(a, b) == -1
    print('PASS library', implementation)

for program in ['program1', 'program1_alt', 'program2']:
    for text in ['1 10 2\n', '1 0 10\n', '1 2\n', '2\n', '2 abc\n',
                 '2 2147483648\n', '1 2 10 extra\n', '3\n']:
        assert run(program, text).returncode != 0, (program, text)
    assert run(program, '').returncode == 0
    assert run(program, '\n \n2 10').returncode == 0
print('PASS input validation and EOF')

directory = root / 'tests/runs' / str(time.time_ns())
directory.mkdir(parents=True)
assert run('program2', '', directory).returncode != 0
print('PASS missing runtime library')
assert run('program1', '0\n').returncode != 0
assert run('program2', '0\n').returncode != 0
print('PASS unsupported command 0')
print('All checks passed')
