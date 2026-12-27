# /// script
# dependencies = ["manifold3d==4.0.0", "numpy", "trimesh", "reportlab"]
# ///
"""Run with uv run frame.py. Front face is on the bed, dimensions in mm."""
from pathlib import Path
import numpy as np
import manifold3d as m
import trimesh

W, H, D = 128, 189, 14  # to foam, button tips at 18
clearance, fit = 0.45, 0.20
lip, rail = 2.4, 9.5
x, y = W/2 + clearance, H/2 + clearance
X, Y = x + rail, y + rail
depth = lip + D
join = 2
CS, M = m.CrossSection, m.Manifold

def box(a,b,c,w,h,d):
    return M.cube((w,h,d)).translate((a,b,c))

def rounded(w,h,r):
    return CS.square((w-2*r,h-2*r),True).offset(r, quality=48)

def polygon(points):
    return CS.hull_points(np.array(points, dtype=float))

def across(points, start, width):
    # Local coordinates (height, depth, width) become world (x,y,z).
    return polygon(points).extrude(width).transform(((0,0,1,start),(1,0,0,0),(0,1,0,0)))

# Rear-view coordinates. The two diagonal radii preserve 5.9 mm of
# material around the sharp corners of the rectangular carrier pocket.
def outline(inset=0):
    pts = []
    for i,(sx,sy) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
        radius = 18 if sx == sy else 3.5
        for t in np.linspace(i*np.pi/2,(i+1)*np.pi/2,33):
            pts.append([sx*(X-radius)+(radius-inset)*np.cos(t),
                        sy*(Y-radius)+(radius-inset)*np.sin(t)])
    return CS([np.asarray(pts)])

# Planar front: every wall starts on a continuous first layer.
outline_full = outline()
body = outline_full.extrude(depth)
body -= box(-x,-y,lip,2*x,2*y,depth)
body -= rounded(98,162,2).extrude(lip+1)
# Side rebates are estimates from the front photograph, relative to centre.
notch_y, key_w, key_in = 68, 8, 1.45
keys = M()
notches = M()
for s in (-1,1):
    for e in (-1,1):
        keys += box(x-key_in if s==1 else -x-.1,e*notch_y-key_w/2,lip-.1,
                    key_in+.1,key_w,2.1)
        notches += box(62.4 if s==1 else -65,e*notch_y-6,lip,2.6,12,4)
body += keys
# One flat-printed split pin for all ten lid positions and the turntable.
# Local Z=0 at underside of the head. Negative Z points into the frame.
def socket():
    cut = box(-1.85,-3.65,-12.9,3.7,7.3,13.4)
    for sign in (-1,1):
        cut += across([(sign*v,-d) for v,d in
            [(3.5,7.88),(4.55,10.18),(4.55,12.9),(3.5,12.9)]],-1.85,3.7)
    return cut

clip = box(-1.6,-5.8,0,3.2,11.6,1.8)
for sign in (-1,1):
    clip += across([(sign*v,-d) for v,d in
        [(.95,-.1),(3.38,-.1),(3.38,9.9),(.95,12.2)]],-1.6,3.2)
    clip += across([(sign*v,-d) for v,d in
        [(2.1,8.4),(3.38,8.75),(4.2,9.6),(4.2,10.05),(3.1,12.2),(1.6,12.2)]],-1.6,3.2)
sockets = [(s*(x+rail/2),b) for s in (-1,1) for b in (-77,-34,-18,22,68)]
cover = outline_full.extrude(1.8)
for a,b in sockets:
    body -= socket().translate((a,b,depth+1.8))
    cover -= socket().translate((a,b,1.8))
def bore(a,b,r):
    return M.cylinder(4,r,quality=48).translate((a,b,-1))

def slot(a,b,w,h,r):
    return rounded(w,h,r).extrude(4).translate((a,b,-1))

# Estimated from the rear photo, in mm from centre as viewed from behind.
for a in (-19.4,-8.9,1.6):
    cover -= bore(a,-8.6,4.7)
for a in (-49.5,49.5):
    cover -= bore(a,-19,2.4)
cover -= slot(-56.8,3.5,12.5,19,3)  # USB-C
cover -= slot(-34,31,21,38,2)        # microSD
cover -= slot(-56,21.5,5,10,2)      # LEDs
cover -= bore(0,46.5,2.5)           # SHTC3
for b in (55,58.5,62):
    cover -= slot(0,b,24,1.9,0.9)
back_top = cover ^ box(-80,-25.85,-1,160,150,5)
back_base = cover ^ box(-80,-110,-1,160,83.85,5)
# Additional solid skin across the joint and pivot. Leave all pin seats
# at the original height, with clearance to remove the heads.
stiffener = outline_full.extrude(1.6).translate((0,0,1.8))
stiffener ^= box(-80,-110,0,160,83.85,5)
for a,b in sockets:
    stiffener -= slot(a,b,8.4,15,2).translate((0,0,1))
back_base += stiffener
# Upper lid now spans the middle joint. Keep the USB opening clear.
for sx in (-X,X-9.5):
    rib = box(sx,-25.5,1.8,9.5,60,1.6)
    for a,b in sockets:
        rib -= slot(a,b,8.4,14,2).translate((0,0,1))
    back_top += rib

# A separate full-depth butterfly key per side. Both recesses open upward.
# The continuous back plate traps the keys and straddles the butt joint.
half = [(2,0),(2,5),(3.1,7),(3.1,13),(2.6,13.5)]
right = [(a,-b) for a,b in half[:0:-1]] + half
profile = CS([np.array(right+[(-a,b) for a,b in right[::-1]])])
brace = profile.extrude(12.4)
pocket = profile.offset(fit,m.JoinType.Miter).extrude(13.5)
centres = [(s*(x+rail/2),join) for s in (-1,1)]
for a,b in centres:
    body -= pocket.translate((a,b,depth-12.65))
upper = body ^ box(-80,join,0,160,180,depth)
lower = body ^ box(-80,-110,0,160,110+join,depth)
# The pivot is equally far from the bottom and right edges.
edge = 43
px, py = X-edge, -Y+edge
boss_h, arm_t = 9, 5
# Shoulder keeps the retainer head clear of the rotating arm.
def post(r,h,a=0,b=0,z=0):
    return M.cylinder(h,r,quality=96).translate((a,b,z))

def polar(r,deg):
    t = np.radians(deg)
    return r*np.array([np.cos(t),np.sin(t)])

def arc(inner,outer,start,end,h,flex=0):
    angles = np.linspace(start,end,round(end-start)+1)
    def edge_at(r,t):
        return polar(r-flex*((t-start)/(end-start))**2,t)
    contour = [edge_at(outer,t) for t in angles]+[edge_at(inner,t) for t in angles[::-1]]
    return CS([np.asarray(contour)]).extrude(h)

# All coordinates relative to the centre of the sliding surface.
track = arc(17,21.4,79,191,4.6)
for angle in (90,180):
    track -= post(2.05,6,*polar(17.95,angle),-0.5)
pin = post(1.9,4.6,*polar(8.5,-45))
base_unit = post(21.5,boss_h,z=-boss_h)
base_unit += track + pin + post(4.85,5.3)
base_unit -= socket().translate((0,0,5.3))
back_base += base_unit.translate((px,py,1.8+boss_h))

# Curved leaf bends in the print plane. Round end enters either detent.
def leaf(flex=0):
    return arc(14.35,16.45,8,90,arm_t,flex) + post(1.55,arm_t,0,16.25-flex)
core = post(12.3,arm_t) + box(-9,-36,0,18,36,arm_t)
core += across([(-36,4),(-36,40),(-31,40),(-16,5),(-16,4)],-9,18)
core += arc(11,16.45,-8,14,arm_t)
core += post(1.4,arm_t,*polar(13.35,14))
core -= post(5.08,7,z=-1)
stop_slot = arc(6.3,10.7,-135,-45,7)
for angle in (-135,-45):
    stop_slot += post(2.2,7,*polar(8.5,angle))
core -= stop_slot.translate((0,0,-1))
arm = core + leaf()
def export(name,solid):
    assert solid.status() == m.Error.NoError
    mesh = solid.to_mesh()
    obj = trimesh.Trimesh(mesh.vert_properties[:,:3],mesh.tri_verts)
    assert obj.is_volume and len(solid.decompose()) == 1 and max(obj.extents)<180
    obj.apply_translation(-obj.bounds[0])
    folder = Path(__file__).parent / ('proovid' if name.startswith('test-') else 'print')
    folder.mkdir(exist_ok=True)
    file = folder / (name+'.stl')
    obj.export(file)
    saved = trimesh.load(file)
    assert saved.is_volume
    above = saved.triangles[:,:,2].max(axis=1) > 1e-5
    assert np.all(saved.face_normals[above,2] >= -0.43)
    print(name, obj.extents.round(2), round(obj.volume/1000,1),'cm3')

if __name__ == '__main__':
    assert (upper ^ lower).volume() < 1e-5
    insert = box(-W/2,-H/2,lip,W,H,D)
    insert -= notches
    assert all((part ^ insert).volume()<1e-5 for part in (upper,lower))
    assert (clip.translate((0,0,5.3)) ^ base_unit).volume()<1e-5
    export('clip',clip.rotate((0,90,0)))
    export('stand',arm)
    export('brace',brace)
    for a,b in centres:
        placed = brace.translate((a,b,depth-12.65))
        assert not any((placed ^ part).volume()>1e-5 for part in
                       (upper,lower,back_top.translate((0,0,depth)),back_base.translate((0,0,depth)),insert))
    for a,b in sockets:
        pin_placed = clip.translate((a,b,depth+1.8))
        for part in (upper,lower,back_top.translate((0,0,depth)),back_base.translate((0,0,depth))):
            assert (pin_placed ^ part).volume()<1e-5
    test = box(x-5,58,0,16,20,20)
    export('test-notch',upper ^ test)
    export('test-lid',back_top ^ test)
    export('test-pivot',base_unit + post(22,1.8,z=-boss_h-1.8))
    # Verify both free seats and swept clearance with a prescribed inward
    # displacement. This is a geometric envelope, not a spring-force model.
    flexed = leaf(1.0)
    assert (flexed ^ post(12.3,5)).volume()<1e-5
    pivot = base_unit + clip.translate((0,0,5.3))
    for angle in range(91):
        moving = arm if angle in (0,90) else core + flexed
        assert (moving.rotate((0,0,angle)) ^ pivot).volume()<1e-5, angle
    for angle in (-4,94):
        assert (core.rotate((0,0,angle)) ^ pin).volume()>0
    sample = box(x-8,join-27,0,24,54,depth+1)
    export('test-bridge',back_top ^ sample)
    for name,part in [('upper',upper),('base',lower)]:
        export(name,part)
        export('test-'+name,part ^ sample)

    for name,part in [('back-top',back_top),('back-base',back_base)]:
        assert ((lower+upper) ^ part.translate((0,0,depth))).volume()<1e-5
        export(name,part)

    # One support-free test print for a complete side joint.
    folder = Path(__file__).parent
    plate = []
    for name,u,v in [('proovid/test-upper',0,39),('proovid/test-base',0,0),
                     ('proovid/test-bridge',26,0),('print/brace',52,0),
                     ('print/clip',52,35),('print/clip',52,55)]:
        part = trimesh.load(folder/(name+'.stl'))
        plate.append(part.apply_translation((u,v,0)))
    combined = trimesh.util.concatenate(plate)
    assert combined.is_volume and max(combined.extents)<70
    combined.export(folder/'proovid'/'liiteproov.stl')

    fasteners = []
    for i in range(14):
        fasteners.append(trimesh.load(folder/'print/clip.stl').apply_translation(
            (i%7*23,i//7*21,0)))
    for i in range(2):
        fasteners.append(trimesh.load(folder/'print/brace.stl').apply_translation(
            (54+i*29,44,0)))
    batch = trimesh.util.concatenate(fasteners)
    assert batch.is_volume and max(batch.extents)<160
    batch.export(folder/'print/kinnitused.stl')

    # Same footprint as base.stl. Five separate pads force long Y moves
    # every layer. The 2 mm ledge should remain symmetric on all four sides.
    probes = []
    for dx,dy in [(0,0)]+[(s*(X-8),e*((Y+join)/2-8)) for s in (-1,1) for e in (-1,1)]:
        pad = box(dx-8,dy-8,0,16,16,.4) + box(dx-6,dy-6,.4,12,12,2.8)
        mesh = pad.to_mesh()
        probes.append(trimesh.Trimesh(mesh.vert_properties[:,:3],mesh.tri_verts))
    witness = trimesh.util.concatenate(probes)
    assert witness.is_volume and np.allclose(witness.extents,[2*X,Y+join,3.2])
    witness.apply_translation(-witness.bounds[0])
    witness.export(folder/'proovid'/'nihketest.stl')

    # Rear-view A4 overlay from the actual sections at mid-thickness.
    from reportlab.pdfgen.canvas import Canvas
    from reportlab.lib.units import mm
    pdf = Canvas(str(Path(__file__).with_name("kontroll.pdf")), pagesize=(210*mm,297*mm))
    pdf.setTitle("PhotoPainter Rev2.1 / 1:1")
    pdf.translate(105*mm,148.5*mm)
    pdf.setFont("Helvetica-Bold",15)
    pdf.drawCentredString(0,132*mm,"PhotoPainter Rev2.1   /   Tagantvaade   /   1:1")
    pdf.setFont("Helvetica",10)
    pdf.drawCentredString(0,123*mm,"Prindi A4-le 100% suuruses. Kontrolljoon peab olema 50 mm.")
    pdf.drawCentredString(0,115*mm,"Joonda punane punktiir 128 x 189 mm kanduriga. Kõlar jääb üles.")
    pdf.setLineWidth(0.35)
    pdf.setStrokeColorRGB(.09,.2,.29)
    for part in (back_top,back_base):
        for points in part.slice(.9).to_polygons():
            path = pdf.beginPath()
            path.moveTo(*(points[0]*mm))
            for pt in points[1:]:
                path.lineTo(*(pt*mm))
            path.close()
            pdf.drawPath(path)
    pdf.circle(px*mm,py*mm,21.5*mm)
    pdf.rect((px-1.85)*mm,(py-3.65)*mm,3.7*mm,7.3*mm)
    pdf.setFillColorRGB(.8,.19,.05)
    for a in (-x,x-key_in):
        for b in (-notch_y,notch_y):
            pdf.rect(a*mm,(b-4)*mm,key_in*mm,8*mm,fill=1,stroke=0)
    pdf.setFillColorRGB(.09,.2,.29)
    pdf.drawCentredString(0,-110*mm,"Punased märgid peavad mahtuma küljesälkudesse.")
    pdf.setStrokeColorRGB(.8,.19,.05)
    pdf.setDash(4,3)
    pdf.rect(-W*mm/2,-H*mm/2,W*mm,H*mm)
    pdf.setDash()
    pdf.setFont("Helvetica",8)
    for a,b,label in [(0,67,"KÕLAR"),(0,40,"SHTC3"),(-34,8,"microSD"),(-56.8,-11,"USB-C"),
                      (-19.4,-17,"KEY"),(-8.9,-17,"BOOT"),(1.6,-17,"PWR"),
                      (-49.5,-26,"MIC 1"),(49.5,-26,"MIC 2"),(-56,29,"LED")]:
        pdf.drawCentredString(a*mm,b*mm,label)
    pdf.setLineWidth(0.8)
    pdf.line(-25*mm,-119*mm,25*mm,-119*mm)
    for a in (-25,25):
        pdf.line(a*mm,-121*mm,a*mm,-117*mm)
    pdf.drawCentredString(0,-125*mm,"50 mm")
    pdf.save()
