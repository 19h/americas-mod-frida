#!/usr/bin/env python3
"""Crack unnamed air/sea sub-handling member hashes against a GTA-V-lineage
vocabulary. Prints matches only (case-kept and lowercased joaat). Read-only."""
import sys, itertools

def joaat(s, lower):
    h = 0
    b = (s.lower() if lower else s).encode('latin1', 'ignore')
    for c in b:
        h = (h + c) & 0xffffffff
        h = (h + (h << 10)) & 0xffffffff
        h ^= h >> 6
    h = (h + (h << 3)) & 0xffffffff
    h ^= h >> 11
    h = (h + (h << 15)) & 0xffffffff
    return h

TARGETS = {
 # flying 6d59c63d
 '04c73d97':'fly+8','cb16f9a7':'fly+68','a8506edd':'fly+116','e75282a2':'fly+120',
 '7846d27d':'fly+124','bd920241':'fly+128','c181ab46':'fly+132','9c0d3988':'fly+136',
 # boat 7998e78d
 '10f05b11':'boat+32','45629eca':'boat+40','73257a4f':'boat+44','4d23bf5f':'boat+48',
 '2ba5bd25':'boat+52','3f9536bc':'boat+53','57812e16':'boat+54','254ba1fc':'boat+55',
 '019209b3':'boat+56','35c44f15':'boat+60','31942e4f':'boat+64','7998e78d':'boat type',
 # sub 75149623
 'd1b83850':'sub+56','8d2aa02c':'sub+68','75149623':'sub type','6d59c63d':'fly type',
 '5ed163ea':'gear type','ff32b352':'gear+56','c6a67b2a':'gear+60','6fa712d2':'gear+64',
 '388ac724':'gear+8','62a15a7f':'gear+24',
}
extra = [l.strip().split('\t') for l in open(sys.argv[1])] if len(sys.argv) > 1 else []
for row in extra:
    if len(row) >= 2:
        TARGETS[row[0].lower()] = row[1]
T = {int(k, 16): v for k, v in TARGETS.items()}

base = """fThrust fThrustFallOff fThrustVectoring fInitialThrust fInitialThrustFallOff
fYawMult fYawStabilise fSideSlipMult fInitialYawMult fRollMult fRollStabilise fInitialRollMult
fPitchMult fPitchStabilise fInitialPitchMult fFormLiftMult fAttackLiftMult fAttackDiveMult
fGearDownDragV fGearDownLiftMult fWindMult fMoveRes vecTurnRes vecSpeedRes
fOnOrientationDoorPosition fOnOrientationDoorPositionOld fGearDoorFrontOpen fGearDoorRearOpen
fGearDoorRearOpen2 fGearDoorRearMOpen fTurublenceMagnitudeMax fTurbulenceMagnitudeMax
fTurbulenceForceMulti fTurbulenceRollTorqueMulti fTurbulencePitchTorqueMulti
fBodyDamageControlEffectMult fInputSensitivityForDifficulty fOnGroundYawBoostSpeedPeak
fOnGroundYawBoostSpeedCap fEngineOffGlideMulti fAfterburnerEffectRadius fAfterburnerEffectDistance
fAfterburnerEffectForceMulti fSubmergeLevelToPullHeliUnderwater fExtraLiftWithRoll handlingType
fBoxFrontMult fBoxRearMult fBoxSideMult fSampleTop fSampleBottom fSampleBottomTestCorrection
fAquaplaneForce fAquaplanePushWaterMult fAquaplanePushWaterCap fAquaplanePushWaterApply
fRudderForce fRudderOffsetSubmerge fRudderOffsetForce fRudderOffsetForceZMult fWaveAudioMult
vecMoveResistance vecTurnResistance fLook_L_R_CamHeight fDragCoefficient fKeelSphereSize
fPropRadius fLowLodAngOffset fLowLodDraughtOffset fImpellerOffset fImpellerForceMult
fDinghySphereBuoyConst fProwRaiseMult fDeepWaterSampleBuoyancyMult fTransmissionMultiplier
fTractionMultiplier vTurnRes fMoveResXY fMoveResZ fPitchAngle fDiveSpeed fRollStab
CFlyingHandlingData CBoatHandlingData CSubmarineHandlingData CSeaPlaneHandlingData
CSpecialFlightHandlingData CTrailerHandlingData CCarHandlingData CBikeHandlingData
fLeftPontoonComponentId fRightPontoonComponentId fPontoonBuoyConst fPontoonSampleSizeFront
fPontoonSampleSizeMiddle fPontoonSampleSizeRear fPontoonLengthFractionForSamples
fPontoonDragCoefficient fPontoonVerticalDampingCoefficientUp fPontoonVerticalDampingCoefficientDown
fKeelSphereSize vecAngularResistance vecAngularResistanceTurbulence fMaxPitchTorque fMaxSteeringRollTorque
fMaxThrust fTransitionDuration fHoverVelocityScale fStabilityAssist fMinSpeedForThrustFalloff
fBrakingThrustScale mode strFlags fGearDownDragMult fMaxSpeed fMaxAltitude fCeiling fBuoyancy
fDivingSpeed fDiveDepth fMaxDepth fMaxDiveDepth fCrushDepth fBuoyancyConst fBuoyConst fSpeed
fTopSpeed fAcceleration fThrottle fRotorSpeed fRotorRadius fLiftMult fDragMult fFloatHeight
nFlags flags uFlags strHandlingFlags fGlideMult fAirDragMult fWaterDragMult fWaveMult
fPropellerRadius fPropellerForce fImpellerRadius fSteeringMult fHullDrag fPlaningSpeed
fKeelForce fBoatFlags bIsAmphibious bHasRudder bHasPropeller fRudderAngle fInitialDragCoeff
fHoverThrust fVtolThrust fVerticalThrust fStallSpeed fStallAngle fMaxRoll fMaxPitch
fTurbulence fTurbulenceMult fWingDamageMult fDamageMult fEngineDamageMult fPropDamageMult
fRotorDamageMult fFuelConsumption fAfterburnerMult fBoostMult fYawStab fPitchStab
fSubmergeLevel fUnderwaterDragMult fPitchStabilise fGroundEffectMult fGroundEffectHeight
"""
words = set(base.split())
hits = {}
for w in words:
    for lower in (False, True):
        h = joaat(w, lower)
        if h in T:
            hits.setdefault(h, set()).add((w, 'lower' if lower else 'case'))
for h, v in sorted(T.items(), key=lambda x: x[1]):
    if h in hits:
        print('%08x\t%s\t%s' % (h, v, sorted(hits[h])))
