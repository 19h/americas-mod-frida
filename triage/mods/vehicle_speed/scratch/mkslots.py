#!/usr/bin/env python3
"""Build jcrack slot files and a targets file for unnamed air/sea handling members.
Writes only into this scratch directory."""
import os
here = os.path.dirname(os.path.abspath(__file__))
REFL = '/media/null/ares/gta6/mod/triage/deep/refl_members.tsv'
TYPES = {'6d59c63d', '7998e78d', '75149623', '5ed163ea', '7f599d2e', 'a1829352', 'b2609050',
         '3a9e7611', 'd683d47e', '28eed199', '0671f6ed', '6375c236', '6bbb5d79', '556f35f5',
         'dd59a158', 'aba6ff99', '88d3a1a3', '8e179807', '0d1b158a', '6dd43925', '65091873',
         '20fccd1c', '84032b5d', '63ce6a7b', '400a266a', '986df8d9', '38598d33', '11122acc',
         'f162038f', 'e6e4f038', 'f19e9b23', 'd7e513ae', 'dc92d839', '30c069e1', '5b0b9de5',
         '68024a86', '9ef79ca4', 'c79b4043', '898bf9de', '479e1a3d', '84a67990', 'adc11c79',
         '072b7fcf', 'd896f2e5', '92bab2a9', 'ca68df05', '4ffb658f', '2d747ac0'}
tg = []
for l in open(REFL):
    p = l.rstrip('\n').split('\t')
    if len(p) > 5 and p[1] in TYPES and p[5] == '':
        tg.append('%s\t%s+%s' % (p[4], p[1], p[3]))
for t in TYPES:
    tg.append('%s\ttype:%s' % (t, t))
open(os.path.join(here, 'targets.tsv'), 'w').write('\n'.join(tg) + '\n')

pre = ['f', 'v', 'vec', 'b', 'n', 'i', 'u', 'm_f', 'fMax', 'fMin', 'fInitial', 'f', 'e', 'str', 'a', 'h', 's']
words = """Thrust FallOff Fall Off Vectoring Initial Yaw Pitch Roll Mult Multi Multiplier Stabilise Stab
Stabilize Side Slip Form Lift Attack Dive Gear Down Drag V Wind Move Res Resistance Turn Speed Body Damage
Control Effect Input Sensitivity For Difficulty On Ground Boost Peak Cap Engine Off Glide Afterburner Radius
Distance Force Submerge Level To Pull Heli Underwater Extra With Turbulence Magnitude Max Min Torque Box
Front Rear Sample Top Bottom Test Correction Aquaplane Push Water Apply Rudder Offset Z Wave Audio Look L R
Cam Height Coefficient Keel Sphere Size Prop Low Lod Ang Draught Impeller Dinghy Buoy Const Prow Raise Deep
Transmission Traction Angle Depth Buoyancy Ceiling Altitude Stall Hover Vtol Vertical Horizontal Transition
Duration Velocity Scale Stability Assist Braking Mode Flags Flag Rotor Blade Rate Accel Acceleration Decel
Throttle Power Steer Steering Rotation Rot Spin Up Time Damping Damp Ratio Bias Lean Bank Tilt Nose Tail
Wing Wings Flap Flaps Elevator Aileron Aero Air Density Ground Effect Landing Takeoff Take Rise Climb Descent
Descend Sink Float Floating Hull Planing Plane Bow Stern Spray Wake Foam Splash Inertia Mass Gravity Weight
Inverse Factor Amount Strength Threshold Limit Clamp Range Rate Delta Response Responsiveness Smoothing
Smooth Blend Curve Exponent Power Fwd Forward Back Backward Reverse Lateral Longitudinal Left Right Centre
Center Point Position Pos Pivot Axis X Y Vector Vec Mult2 Gain Error Target Desired Current Idle Full Half
Start Stop Brake Handbrake Boat Plane Heli Sub Jet Ski Seaplane Pontoon Engine Fuel Propeller Blades Count
Num Radius Depth Surface Drift Grip Friction Spring Compression Rebound Extension Contact Wheel Wheels
Steady State Recovery Recover Auto Level Leveling Hold Dead Zone Deadzone Lock Override Collision Impact Crash
Ped Driver Player AI Ai Base Default Initial Final Total Overall Global Local World Relative Linear Angular Rotational
Resist Damper Spin Lag Delay Timer Sec Seconds Ms Kph Mph Mps Knots Feet Meters m Degrees Deg Rad Radians""".split()
words = sorted(set(words))
open(os.path.join(here, 'slot_pre.txt'), 'w').write('\n'.join(sorted(set(pre))) + '\n')
open(os.path.join(here, 'slot_w.txt'), 'w').write('\n'.join(words) + '\n')
open(os.path.join(here, 'slot_w0.txt'), 'w').write('\n' + '\n'.join(words) + '\n')
print(len(tg), 'targets', len(words), 'words')
