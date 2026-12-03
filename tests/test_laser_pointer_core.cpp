#include "LaserPointerCore.h"

#include <cassert>
#include <cmath>
#include <cstdio>

namespace
{
using namespace LaserPointerCore;

bool NearlyEqual(const double A, const double B, const double Eps = 1e-6)
{
	return std::fabs(A - B) <= Eps;
}

bool NearlyEqualColor(const LinearRGBA& A, const LinearRGBA& B)
{
	return NearlyEqual(A.R, B.R, 1e-4)
		&& NearlyEqual(A.G, B.G, 1e-4)
		&& NearlyEqual(A.B, B.B, 1e-4)
		&& NearlyEqual(A.A, B.A, 1e-4);
}

void TestToggleAndUnequip()
{
	assert(ToggleLaserActive(false) == true);
	assert(ToggleLaserActive(true) == false);
	assert(ResolveLaserActiveOnUnequip(false) == false);
	assert(ResolveLaserActiveOnUnequip(true) == false);
}

void TestColorResolution()
{
	const LinearRGBA Black{ 0.0f, 0.0f, 0.0f, 1.0f };
	const LinearRGBA ZeroAlpha{ 0.2f, 0.8f, 0.4f, 0.0f };
	const LinearRGBA Teal{ 0.1f, 0.75f, 0.85f, 0.5f };
	const LinearRGBA Purple{ 0.6f, 0.2f, 0.9f, 1.0f };

	assert(!IsUsableLaserColor(Black));
	assert(!IsUsableLaserColor(ZeroAlpha));
	assert(IsUsableLaserColor(Teal));

	// Prefers PlayerState non-black color and forces alpha = 1.0
	assert(NearlyEqualColor(
		ResolveLaserColor(true, Teal, Purple),
		LinearRGBA{ 0.1f, 0.75f, 0.85f, 1.0f }));

	// Falls back to cached character color if PlayerState missing or black
	assert(NearlyEqualColor(
		ResolveLaserColor(false, Teal, Purple),
		Purple));
	assert(NearlyEqualColor(
		ResolveLaserColor(true, Black, Purple),
		Purple));
	assert(NearlyEqualColor(
		ResolveLaserColor(true, ZeroAlpha, Purple),
		Purple));

	// Falls back to FICSIT Orange if both unusable
	assert(NearlyEqualColor(
		ResolveLaserColor(true, Black, Black),
		DefaultFicsitOrange));
	assert(NearlyEqualColor(
		ResolveLaserColor(false, Purple, ZeroAlpha),
		DefaultFicsitOrange));
}

void TestFirstPersonOriginAndMuzzleClamping()
{
	const Vec3 Eye{ 100.0, 200.0, 300.0 };
	const Vec3 Forward{ 1.0, 0.0, 0.0 };
	const Vec3 Right{ 0.0, 1.0, 0.0 };
	const Vec3 Up{ 0.0, 0.0, 1.0 };

	// Normal open space / >= 45 UU
	const Vec3 NormalOrigin = ComputeFirstPersonOrigin(Eye, Forward, Right, Up, false, 0.0);
	assert(NearlyEqual(NormalOrigin.X, 135.0));
	assert(NearlyEqual(NormalOrigin.Y, 220.0));
	assert(NearlyEqual(NormalOrigin.Z, 284.0));

	const Vec3 EdgeOrigin = ComputeFirstPersonOrigin(Eye, Forward, Right, Up, true, 45.0);
	assert(NearlyEqual(EdgeOrigin.X, 135.0));

	// Hugging wall at 25 UU -> forward offset clamps to 15.0
	const Vec3 MidWallOrigin = ComputeFirstPersonOrigin(Eye, Forward, Right, Up, true, 25.0);
	assert(NearlyEqual(MidWallOrigin.X, 115.0));
	assert(NearlyEqual(MidWallOrigin.Y, 220.0));
	assert(NearlyEqual(MidWallOrigin.Z, 284.0));

	// Very close wall at 8 UU -> forward offset floors at 5.0
	const Vec3 VeryCloseOrigin = ComputeFirstPersonOrigin(Eye, Forward, Right, Up, true, 8.0);
	assert(NearlyEqual(VeryCloseOrigin.X, 105.0));

	// Muzzle wall clamping
	const Vec3 Camera{ 0.0, 0.0, 0.0 };
	const Vec3 RawMuzzle{ 40.0, 20.0, -10.0 };

	const Vec3 UnclampedMiss = ClampMuzzleOriginNearWall(Camera, RawMuzzle, false, 10.0);
	assert(NearlyEqual(UnclampedMiss.X, 40.0));
	assert(NearlyEqual(UnclampedMiss.Y, 20.0));

	const Vec3 UnclampedFar = ClampMuzzleOriginNearWall(Camera, RawMuzzle, true, 45.0);
	assert(NearlyEqual(UnclampedFar.X, 40.0));

	const Vec3 CloseMuzzle = ClampMuzzleOriginNearWall(Camera, RawMuzzle, true, 26.5);
	// (26.5 - 8.0) / 37.0 = 0.5
	assert(NearlyEqual(CloseMuzzle.X, 20.0));
	assert(NearlyEqual(CloseMuzzle.Y, 10.0));
	assert(NearlyEqual(CloseMuzzle.Z, -5.0));

	const Vec3 UltraCloseMuzzle = ClampMuzzleOriginNearWall(Camera, RawMuzzle, true, 2.0);
	// clamped t = 0.05
	assert(NearlyEqual(UltraCloseMuzzle.X, 2.0));
	assert(NearlyEqual(UltraCloseMuzzle.Y, 1.0));
	assert(NearlyEqual(UltraCloseMuzzle.Z, -0.5));
}

void TestBeamLengthAndImpactOffsetsAndDotScale()
{
	assert(NearlyEqual(
		ComputeBeamSegmentLength(Vec3{ 10.0, 20.0, 30.0 }, Vec3{ 13.0, 24.0, 30.0 }),
		5.0));
	assert(NearlyEqual(
		ComputeBeamSegmentLength(Vec3{ 1.0, 2.0, 3.0 }, Vec3{ 1.0, 2.0, 3.0 }),
		0.0));

	const Vec3 HitPoint{ 500.0, 0.0, 100.0 };
	const Vec3 Normal{ 0.0, -1.0, 0.0 };

	const Vec3 DotPos = ComputeImpactDotPosition(HitPoint, Normal);
	assert(NearlyEqual(DotPos.X, 500.0));
	assert(NearlyEqual(DotPos.Y, -2.0));
	assert(NearlyEqual(DotPos.Z, 100.0));

	const Vec3 LightPos = ComputeImpactLightPosition(HitPoint, Normal);
	assert(NearlyEqual(LightPos.X, 500.0));
	assert(NearlyEqual(LightPos.Y, -4.0));
	assert(NearlyEqual(LightPos.Z, 100.0));

	assert(NearlyEqual(ComputeImpactDotSize(0.0), 5.5, 1e-4));
	assert(NearlyEqual(ComputeImpactDotSize(200.0), 5.5, 1e-4));
	assert(NearlyEqual(ComputeImpactDotSize(1000.0), 14.0, 1e-4));
	assert(NearlyEqual(ComputeImpactDotSize(10000.0), 32.0, 1e-4));
	assert(!std::isnan(ComputeImpactDotSize(-50.0)));
}
} // namespace

int main()
{
	TestToggleAndUnequip();
	TestColorResolution();
	TestFirstPersonOriginAndMuzzleClamping();
	TestBeamLengthAndImpactOffsetsAndDotScale();
	std::printf("All LaserPointerCore C++20 unit tests passed.\n");
	return 0;
}
