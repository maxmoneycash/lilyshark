"""Front-layer withdrawal, shared by rendering and clearance verification."""
DURATION = 15
FPS = 30
GROUPS = ('front_controls', 'display')

def smooth(value):
    value = min(1,max(0,value))
    return value*value*(3-2*value)

def phase(t,start,end):
    return smooth((t-start)/(end-start))

def assembly_pose(t,portrait=False):
    front_lift = phase(t,.35,1.2)
    front_slide = phase(t,1.2,2.3)
    display_lift = phase(t,1.25,2.0)
    display_slide = phase(t,2.0,2.9)
    if portrait:
        front = (-.010*front_slide,.145*front_slide,.070*front_lift)
        display = (.010*display_slide,-.135*display_slide,.040*display_lift)
    else:
        front = (-.135*front_slide,0,.070*front_lift)
        display = (.115*display_slide,0,.040*display_lift)
    return {name:{'location':point,'rotation':(0,0,0)}
            for name,point in zip(GROUPS,[front,display])}
