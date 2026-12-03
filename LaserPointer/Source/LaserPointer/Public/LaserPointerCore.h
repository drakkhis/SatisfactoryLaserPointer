#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace LaserPointerCore
{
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

inline constexpr bool ToggleLaserActive(const bool bCurrentActive)
{
	return !bCurrentActive;
}

inline constexpr bool ResolveLaserActiveOnUnequip(const bool bCurrentActive)
{
	(void)bCurrentActive;
	return false;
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

inline Vec3 ClampMuzzleOriginNearWall(
	const Vec3& CameraOrigin,
	const Vec3& RawMuzzleOrigin,
	const bool bHasHit,
	const double HitDistance)
{
	if (!bHasHit || HitDistance >= 45.0)
	{
		return RawMuzzleOrigin;
	}

	const double T = std::clamp((HitDistance - 8.0) / 37.0, 0.05, 1.0);
	return Vec3{
		CameraOrigin.X + (RawMuzzleOrigin.X - CameraOrigin.X) * T,
		CameraOrigin.Y + (RawMuzzleOrigin.Y - CameraOrigin.Y) * T,
		CameraOrigin.Z + (RawMuzzleOrigin.Z - CameraOrigin.Z) * T
	};
}

inline double ComputeBeamSegmentLength(const Vec3& Start, const Vec3& End)
{
	const double Dx = End.X - Start.X;
	const double Dy = End.Y - Start.Y;
	const double Dz = End.Z - Start.Z;
	return std::sqrt(Dx * Dx + Dy * Dy + Dz * Dz);
}

inline Vec3 ComputeImpactDotPosition(const Vec3& ImpactPoint, const Vec3& ImpactNormal)
{
	return Vec3{
		ImpactPoint.X + ImpactNormal.X * 2.0,
		ImpactPoint.Y + ImpactNormal.Y * 2.0,
		ImpactPoint.Z + ImpactNormal.Z * 2.0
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
	return static_cast<float>(std::clamp(ClampedDist * 0.014, 5.5, 32.0));
}
} // namespace LaserPointerCore
