"""Seekable enclosure choreography. Coordinates are metres; Y is vertical."""
import math

DURATION = 15
FPS = 30

def clamp(v):
    return max(0.0, min(1.0, v))

def smooth(v):
    t = clamp(v)
    return t * t * (3 - 2 * t)

def channel(keys, t):
    if t <= keys[0][0]:
        return keys[0][1]
    for (ta, va), (tb, vb) in zip(keys, keys[1:]):
        if t <= tb:
            u = smooth((t-ta)/(tb-ta))
            if isinstance(va, (list, tuple)):
                return tuple(a+(b-a)*u for a, b in zip(va, vb))
            return va+(vb-va)*u
    return keys[-1][1]

def assembly_pose(amount, portrait=False):
    """Lift, separate, then turn. Reversing seats the battery before the cover."""
    a = clamp(amount)
    shell_lift = smooth(a/.17)
    shell_slide = smooth((a-.17)/.33)
    shell_turn = smooth((a-.50)/.24)
    pack_lift = smooth((a-.18)/.17)
    pack_slide = smooth((a-.35)/.25)
    pack_turn = smooth((a-.70)/.30)
    shell_x,shell_y = (.030,-.145) if portrait else (.16,-.018)
    pack_x,pack_y = (-.020,.115) if portrait else (-.11,-.010)
    shell_depth = -.120 if portrait else -.065
    pack_depth = -.045 if portrait else -.035
    shell = {"location": (shell_x*shell_slide, shell_y*shell_slide, shell_depth*shell_lift),
             "rotation": (0, math.radians(205)*shell_turn, math.radians(-14)*shell_turn if portrait else 0)}
    return {
        "back_shell": shell,
        "antenna": {k: tuple(v) for k, v in shell.items()},
        "battery": {"location": (pack_x*pack_slide, pack_y*pack_slide, pack_depth*pack_lift),
                    "rotation": (0, math.pi*pack_turn, 0)},
    }

def amount_at(t):
    # The return allocates time to the flips, then closes the translation gap.
    # Both directions traverse exactly the same clearance-checked pose path.
    closing = channel([(12.75,1.0),(13.35,.70),(13.90,.50),(14.20,.17),(14.50,0.0)],t)
    return clamp((t-.35)/3.0) * closing

def pose_at(t):
    return assembly_pose(amount_at(t))

def antenna_pose(amount):
    """Withdraw the complete patch/coax assembly, then tip its face forward.

    Pivot is the ceramic body's center in rear-cover coordinates. Compensating
    the translation keeps the pivot fixed during rotation, rather than swinging
    the antenna around the handset's origin.
    """
    a = clamp(amount)
    lift = .055*smooth(a/.55)
    angle = math.radians(60)*smooth((a-.55)/.45)
    cy,cz = .0523,.0005
    return {'location':(0,cy-(cy*math.cos(angle)-cz*math.sin(angle)),
                        lift+cz-(cy*math.sin(angle)+cz*math.cos(angle))),
            'rotation':(angle,0,0)}

def antenna_amount_at(t):
    return smooth((t-6.25)/1.15)*(1-smooth((t-9.70)/.9))
