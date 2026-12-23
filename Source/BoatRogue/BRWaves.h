// BRWaves.h
// THE one wave function. The water mesh, boats, sharks, wreckage, mines and trash all read it,
// so everything moves together. Change the numbers here to make the sea calmer or rougher.
#pragma once

#include "CoreMinimal.h"

namespace BR
{
	// Height of the sea (relative to flat water) at a world position and time
	inline float WaveHeight(double X, double Y, float Time)
	{
		const float A = float(X * 0.0039 + Y * 0.0022) + Time * 1.6f;  // long swell
		const float B = float(X * -0.0031 + Y * 0.0072) + Time * 2.1f; // short chop
		return 12.f * FMath::Sin(A) + 7.f * FMath::Sin(B);
	}

	// Rotation that lays something flat against the wave surface
	inline FQuat WaveTilt(double X, double Y, float Time)
	{
		const float Step = 60.f;
		const float Dx = (WaveHeight(X + Step, Y, Time) - WaveHeight(X - Step, Y, Time)) / (2.f * Step);
		const float Dy = (WaveHeight(X, Y + Step, Time) - WaveHeight(X, Y - Step, Time)) / (2.f * Step);
		return FQuat::FindBetweenNormals(FVector::UpVector, FVector(-Dx, -Dy, 1.f).GetSafeNormal());
	}
}
