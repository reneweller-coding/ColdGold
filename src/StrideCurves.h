/**
 * @file StrideCurves.h
 * @brief A running stride measured from motion capture: written by tools/stride_curves.py, not by hand. The takes:
 *        CMU (09_01, 09_02, 09_04, 09_05, 09_07, 09_08, 09_09, 09_11), 8 strides, left and right as one.
 * @author Rene Weller
 */
#pragma once

namespace coldgold::stride
{

// The foot on the ground, from its landing to its leaving (evenly spaced).
inline constexpr float StandPitch[] = { 0.0000f, 0.0242f, 0.0643f, 0.1364f, 0.2356f, 0.3688f, 0.5583f, 0.7949f, 0.9961f };   ///< the heel's rise above its lowest (rad)

// The foot in the air, from its leaving to the next landing.
inline constexpr float AirWay[] = { 0.0000f, -0.0897f, -0.1581f, -0.1848f, -0.1688f, -0.0947f, 0.0369f, 0.1981f, 0.3381f, 0.4458f, 0.5619f, 0.6892f, 0.8318f, 0.9988f, 1.0955f, 1.0894f, 1.0000f };   ///< the ankle's way ahead (0 where it left, 1 where it lands)
inline constexpr float AirHeight[] = { 0.0000f, 0.0694f, 0.1470f, 0.2282f, 0.3121f, 0.3769f, 0.4099f, 0.4040f, 0.3704f, 0.3169f, 0.2478f, 0.1729f, 0.1086f, 0.0610f, 0.0388f, 0.0232f, 0.0000f };   ///< the ankle's height over the line from leaving to landing (leg lengths)
inline constexpr float AirPitch[] = { 0.9961f, 1.1790f, 1.3174f, 1.5111f, 1.7718f, 1.9222f, 1.9621f, 1.8854f, 1.6740f, 1.3871f, 1.0654f, 0.7499f, 0.4165f, 0.1606f, -0.0437f, -0.0955f, -0.0208f };   ///< the foot's angle, the toes down (rad)
inline constexpr float AirSide[] = { 0.0000f, 0.0070f, 0.0073f, 0.0065f, 0.0094f, 0.0154f, 0.0236f, 0.0330f, 0.0396f, 0.0470f, 0.0478f, 0.0497f, 0.0495f, 0.0476f, 0.0420f, 0.0227f, 0.0000f };   ///< the ankle's way outward (leg lengths)

// The hips over the whole stride, from the landing of one foot to its next.
inline constexpr float HipHeight[] = { -0.0172f, -0.0416f, -0.0421f, -0.0214f, 0.0084f, 0.0329f, 0.0465f, 0.0346f, -0.0172f, -0.0416f, -0.0421f, -0.0214f, 0.0084f, 0.0329f, 0.0465f, 0.0346f, -0.0172f };   ///< their rise (leg lengths)
inline constexpr float HipYaw[] = { 0.0329f, 0.0502f, 0.0371f, 0.0476f, 0.0305f, 0.0126f, 0.0080f, -0.0137f, -0.0370f, -0.0543f, -0.0412f, -0.0517f, -0.0346f, -0.0167f, -0.0121f, 0.0096f, 0.0329f };   ///< their turn, the landing leg's side back + (rad)
inline constexpr float HipRoll[] = { -0.0140f, 0.0459f, 0.0726f, 0.0861f, 0.0801f, 0.0818f, 0.1079f, 0.1023f, 0.0157f, -0.0441f, -0.0709f, -0.0843f, -0.0783f, -0.0801f, -0.1061f, -0.1005f, -0.0140f };   ///< their tilt, the landing leg's side up + (rad)

}   // namespace coldgold::stride
