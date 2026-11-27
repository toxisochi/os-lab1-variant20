from pathlib import Path
import subprocess
import time

root = Path(__file__).resolve().parents[1]
runs = root / 'tests' / 'runs' / str(time.time_ns())
runs.mkdir(parents=True)


def workspace(name):
    path = runs / name
    path.mkdir()
    for program in ('parent', 'child1', 'child2'):
        (path / program).symlink_to(root / program)
    return path


def check_resources(pid):
    assert not list(Path('/dev/shm').glob(f'os_lab3_{pid}_*'))
    assert not list(Path('/dev/shm').glob(f'sem.os_lab3_{pid}_*'))


def run_case(name, lines, final_newline=True):
    path = workspace(name)
    text = 'short.txt\nlong.txt\n' + '\n'.join(lines)
    if lines and final_newline:
        text += '\n'
    process = subprocess.Popen(['./parent'], cwd=path, stdin=subprocess.PIPE,
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    output, errors = process.communicate(text.encode(), timeout=20)
    assert process.returncode == 0, (name, errors)
    expected_short = ''.join(line[::-1] + '\n' for line in lines if len(line) <= 10)
    expected_long = ''.join(line[::-1] + '\n' for line in lines if len(line) > 10)
    assert (path / 'short.txt').read_bytes() == expected_short.encode(), name
    assert (path / 'long.txt').read_bytes() == expected_long.encode(), name
    check_resources(process.pid)
    print('PASS', name)


run_case('boundaries', ['', 'Hello', '1234567890', '12345678901', 'Привет',
                        'абвгдежзийк', '🙂' * 10, '🙂' * 11])
run_case('long_chunks', ['аб🙂xyz' * 20000, 'a' * 4000, 'б' * 2001, '', 'last'], False)
run_case('many_lines', [('abc' if i % 2 else 'long message ') + str(i)
                        for i in range(1500)])
run_case('empty_input', [])

processes = []
for i in range(2):
    path = workspace(f'parallel_{i}')
    process = subprocess.Popen(['./parent'], cwd=path, stdin=subprocess.PIPE,
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    process.stdin.write(b'short.txt\nlong.txt\nhello\n12345678901\n')
    process.stdin.flush()
    processes.append((process, path))
for process, path in processes:
    _, errors = process.communicate(timeout=10)
    assert process.returncode == 0, errors
    assert (path / 'short.txt').read_bytes() == b'olleh\n'
    assert (path / 'long.txt').read_bytes() == b'10987654321\n'
    check_resources(process.pid)
print('PASS simultaneous instances')

for name, filenames in [('existing_file', 'short.txt\nlong.txt\n'),
                        ('bad_directory', 'missing/out.txt\nlong.txt\n'),
                        ('same_names', 'short.txt\nshort.txt\n'),
                        ('missing_names', '')]:
    path = workspace(name)
    if name == 'existing_file':
        (path / 'short.txt').write_text('KEEP')
    process = subprocess.Popen(['./parent'], cwd=path, stdin=subprocess.PIPE,
                               stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    process.communicate((filenames + ('Hello\n' * 8 if filenames else '')).encode(), timeout=10)
    assert process.returncode != 0, name
    if name == 'existing_file':
        assert (path / 'short.txt').read_text() == 'KEEP'
    check_resources(process.pid)
    print('PASS', name)

print('All checks passed. Results:', runs)
