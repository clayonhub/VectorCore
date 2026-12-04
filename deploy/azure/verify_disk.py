"""Run as node UID on a disposable directory on the target ext4 volume."""
import fcntl, os, sys, tempfile
from pathlib import Path

with tempfile.TemporaryDirectory(dir=sys.argv[1]) as path:
    base = Path(path)
    lock = (base / "lock").open("w")
    fcntl.flock(lock, fcntl.LOCK_EX)
    other = (base / "lock").open("a")
    try:
        fcntl.flock(other, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        pass
    else:
        raise RuntimeError("second writer accepted")
    for data in (b"before", b"after"):
        with (base / "temp").open("wb") as f:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        os.replace(base / "temp",base / "snapshot")
        fd = os.open(base, os.O_DIRECTORY)
        os.fsync(fd)
        os.close(fd)
        assert (base / "snapshot").read_bytes() == data
    lock.close()
    other.close()
print("Lock exclusion, file and directory sync calls, and replacement passed. Test actual recovery separately.")
