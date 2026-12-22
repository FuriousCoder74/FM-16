"""Shared host output checks. Validate every destination before replacing any."""
from pathlib import Path
from tempfile import NamedTemporaryFile


def check_outputs(paths, inputs):
    seen = set(inputs)
    for path in paths:
        target = path.resolve()
        if path.is_symlink() or target in seen or (path.exists() and
                (not path.is_file() or any(p.exists() and path.samefile(p) for p in seen))):
            raise ValueError(f'unsafe output or input collision: {path}')
        seen.add(target)


def write_output(path, data, inputs):
    check_outputs([path], inputs)
    tmp = NamedTemporaryFile(dir=path.parent, delete=False)
    try:
        with tmp:
            tmp.write(data)
        Path(tmp.name).replace(path)
    finally:
        Path(tmp.name).unlink(missing_ok=True)
