// Unreal <-> Jolt units and axes, shared by every file of the module that talks to Jolt.

#pragma once

// Include after CoreMinimal and Jolt/Jolt.h (this header uses both and includes neither, so the include order of each .cpp stays visible).

namespace GSTNJolt
{
	// Unreal is centimetres, Z up, left-handed; Jolt is metres, Y up, right-handed. A point maps as (X, Z, Y) / 100: swapping two axes also
	// flips handedness, which is why the quaternion's vector part changes sign. Double -> float rounding and the * / by 100 are IEEE
	// operations with one result, so the same input gives the same bits on every machine (the module builds with FPSemantics Precise).
	// J0's reference hashes were taken with exactly these expressions: changing one changes them.

	inline JPH::Vec3 ToJolt(const FVector& V)
	{
		return JPH::Vec3(float(V.X / 100.0), float(V.Z / 100.0), float(V.Y / 100.0));
	}
	inline JPH::Vec3 ToJoltExtent(const FVector& V)
	{
		return JPH::Vec3(float(FMath::Abs(V.X) / 100.0), float(FMath::Abs(V.Z) / 100.0), float(FMath::Abs(V.Y) / 100.0));
	}
	inline FVector FromJolt(JPH::Vec3Arg V)
	{
		return FVector(double(V.GetX()) * 100.0, double(V.GetZ()) * 100.0, double(V.GetY()) * 100.0);
	}
	inline FVector FromJoltDirection(JPH::Vec3Arg V)
	{
		return FVector(double(V.GetX()), double(V.GetZ()), double(V.GetY()));
	}
	inline JPH::Quat ToJolt(const FQuat& Q)
	{
		return JPH::Quat(float(-Q.X), float(-Q.Z), float(-Q.Y), float(Q.W)).Normalized();
	}
	inline FQuat FromJolt(JPH::QuatArg Q)
	{
		return FQuat(-double(Q.GetX()), -double(Q.GetZ()), -double(Q.GetY()), double(Q.GetW()));
	}
}
