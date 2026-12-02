#pragma once

#include <algorithm>
#include <cstdint>

namespace LaserPointerCore
{
enum class ELightModeValue : uint8_t
{
	Off = 0,
	Flashlight = 1,
	Laser = 2
};

struct Vec3
{
	double X = 0.0;
	double Y = 0.0;
	double Z = 0.0;
};

struct LinearRGBA
{
	float R = 0.0f;
	float G = 0.0f;
	float B = 0.0f;
	float A = 1.0f;
};

constexpr LinearRGBA DefaultFicsitOrange{ 0.98f, 0.32f, 0.02f, 1.0f };
constexpr double DefaultMaxLaserDistance = 10000.0;

inline constexpr bool IsValidLightModeRaw(const uint8_t Raw)
{
	return Raw <= static_cast<uint8_t>(ELightModeValue::Laser);
}

inline constexpr ELightModeValue SanitizeLightMode(const ELightModeValue Mode)
{
	const uint8_t Raw = static_cast<uint8_t>(Mode);
	return IsValidLightModeRaw(Raw) ? Mode : ELightModeValue::Off;
}

inline constexpr ELightModeValue CycleLightMode(const ELightModeValue Current)
{
	switch (Current)
	{
	case ELightModeValue::Off:
		return ELightModeValue::Flashlight;
	case ELightModeValue::Flashlight:
		return ELightModeValue::Laser;
	case ELightModeValue::Laser:
	default:
		return ELightModeValue::Off;
	}
}

inline constexpr ELightModeValue ToggleLaserIndependent(const ELightModeValue Current)
{
	return (Current == ELightModeValue::Laser) ? ELightModeValue::Off : ELightModeValue::Laser;
}

inline constexpr ELightModeValue InitialModeFromVanillaFlashlight(const bool bVanillaFlashlightOn)
{
	return bVanillaFlashlightOn ? ELightModeValue::Flashlight : ELightModeValue::Off;
}

inline constexpr bool IsUsableLaserColor(const LinearRGBA& Color)
{
	return Color.A > 0.0f && (Color.R > 0.001f || Color.G > 0.001f || Color.B > 0.001f);
}

inline constexpr LinearRGBA ResolveLaserColor(
	const bool bHasPlayerStateColor,
	const LinearRGBA& PlayerStatePrimary,
	const LinearRGBA& CachedPrimary)
{
	if (bHasPlayerStateColor && IsUsableLaserColor(PlayerStatePrimary))
	{
		return LinearRGBA{ PlayerStatePrimary.R, PlayerStatePrimary.G, PlayerStatePrimary.B, 1.0f };
	}
	if (IsUsableLaserColor(CachedPrimary))
	{
		return LinearRGBA{ CachedPrimary.R, CachedPrimary.G, CachedPrimary.B, 1.0f };
	}
	return DefaultFicsitOrange;
}

inline Vec3 ComputeFirstPersonOrigin(
	const Vec3& Eye,
	const Vec3& Forward,
	const Vec3& Right,
	const Vec3& Up,
	const bool bHasHit,
	const double HitDistance)
{
	const double ForwardOffset = (bHasHit && HitDistance < 45.0)
		? std::clamp(HitDistance - 10.0, 5.0, 35.0)
		: 35.0;

	return Vec3{
		Eye.X + Forward.X * ForwardOffset + Right.X * 20.0 - Up.X * 16.0,
		Eye.Y + Forward.Y * ForwardOffset + Right.Y * 20.0 - Up.Y * 16.0,
		Eye.Z + Forward.Z * ForwardOffset + Right.Z * 20.0 - Up.Z * 16.0
	};
}

inline Vec3 ComputeImpactDotPosition(const Vec3& ImpactPoint, const Vec3& ImpactNormal)
{
	return Vec3{
		ImpactPoint.X + ImpactNormal.X * 1.5,
		ImpactPoint.Y + ImpactNormal.Y * 1.5,
		ImpactPoint.Z + ImpactNormal.Z * 1.5
	};
}

inline Vec3 ComputeImpactLightPosition(const Vec3& ImpactPoint, const Vec3& ImpactNormal)
{
	return Vec3{
		ImpactPoint.X + ImpactNormal.X * 4.0,
		ImpactPoint.Y + ImpactNormal.Y * 4.0,
		ImpactPoint.Z + ImpactNormal.Z * 4.0
	};
}

inline float ComputeImpactDotSize(const double BeamDistance)
{
	const double ClampedDist = std::max(0.0, BeamDistance);
	return static_cast<float>(std::clamp(ClampedDist * 0.008, 3.0, 18.0));
}
} // namespace LaserPointerCore
