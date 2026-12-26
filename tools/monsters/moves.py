"""Movements that several creatures share."""
import math

from .shape import vec


def wave(t, late=0.):
    """Up and down once a round, from -1 to 1."""
    return math.sin((t - late) * math.tau)


def ease(t, begin=0., end=1.):
    """From 0 to 1 between two moments, softly."""
    t = min(max((t - begin) / (end - begin), 0), 1)
    return t * t * (3 - 2 * t)


def bump(t, begin, top, end):
    """Up to 1 at the top and down again."""
    return ease(t, begin, top) - ease(t, top, end)


def step(t, length, lift, stands):
    """Where a foot is in its round: forward and up. It stands for a part of the time, and the ground takes it back."""
    t %= 1
    if t < stands:
        return length * (.5 - t / stands), 0
    t = (t - stands) / (1 - stands)
    return length * (ease(t) - .5), lift * math.sin(math.pi * t)


class Legs:
    """The feet of a creature. Each: the bones of its leg, where it stands, and when in the round it steps."""

    def __init__(self, feet):
        self.feet = feet

    def stand(self, pose, moved=None):
        for name, (upper, lower, end, place, _) in self.feet.items():
            pose.reach(upper, lower, vec(*place) + vec(*(moved or {}).get(name, (0, 0, 0))), end)

    def walk(self, pose, t, length, lift, stands, late=None):
        moved = {}
        for name, foot in self.feet.items():
            x, y = step(t - (late or {}).get(name, foot[4]), length, lift, stands)
            moved[name] = (x, y, 0)
        self.stand(pose, moved)

    def let_go(self, pose, share, pitch=25):
        """They hang loose when it is dead. `share` from 0 to 1."""
        for name, (upper, lower, _, place, _) in self.feet.items():
            front = 1 if place[0] > 0 else -1
            pose.turn(upper, pitch=pitch * front * share)
            pose.turn(lower, pitch=-pitch * .8 * front * share)


def fall(pose, body, t, height, side=1):
    """Tips over onto its side and lies there. `height` is half of how wide it is."""
    down = ease(t, .1, .75)
    pose.turn(body, roll=88 * side * down)
    head = pose.rig.bones[pose.rig.numbers[body]].head
    pose.move(y=(height - head[1]) * down + .06 * bump(t, .72, .82, 1) * height)
