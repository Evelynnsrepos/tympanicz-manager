# Running r4u and ffmpeg, and ending them in the middle when somebody pressed Stop or Pause.
import subprocess

LISTEN = 5   # seconds between looks whether somebody did


class Stopped(Exception):
    """Somebody pressed Stop or Pause, or chose another voice. What the program had written and said until then."""

    def __init__(self, out=b"", said=()):
        super().__init__()
        self.out, self.said = out, list(said)


def run(args, input=None, stopped=None, said=None):
    """What the program writes; what it says on stderr is added to the list `said`. `stopped` is asked every few seconds; the program ends as soon as it says yes."""
    p = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    while True:
        try:
            out, err = p.communicate(input, timeout=LISTEN if stopped else None)
            break
        except subprocess.TimeoutExpired:
            input = None   # it is on its way already, and must not be given twice
            if stopped():
                p.kill()
                out, err = p.communicate()
                raise Stopped(out, err.decode(errors="replace").splitlines()) from None
    if p.returncode:
        lines = err.decode(errors="replace").strip().splitlines()
        raise RuntimeError(lines[-1] if lines else f"{args[0]} stopped ({p.returncode})")
    if said is not None:
        said.extend(err.decode(errors="replace").splitlines())
    return out
