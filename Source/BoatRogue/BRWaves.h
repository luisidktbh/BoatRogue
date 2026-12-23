// BRWaves.h
// THE one wave function. The water mesh, boats, sharks, wreckage, mines and trash all read it,
// so everything moves together. Change the numbers here to make the sea calmer or rougher.
#pragma once

#include "CoreMinimal.h"

namespace BR
{
	constexpr float WaveCell = 160.f; // size of the water's facets

	// The smooth wave. Only the water's corner points use this directly.
	inline float SmoothWave(double X, double Y, float Time)
	{
		const float A = float(X * 0.0039 + Y * 0.0022) + Time * 1.6f;  // long swell
		const float B = float(X * -0.0031 + Y * 0.0072) + Time * 2.1f; // short chop
		return 12.f * FMath::Sin(A) + 7.f * FMath::Sin(B);
	}

	// Height of the VISIBLE water at a world position: the flat facet between the corner points.
	// Using the smooth wave here would leave things hovering above or sinking below the facets.
	inline float WaveHeight(double X, double Y, float Time)
	{
		const double X0 = FMath::FloorToDouble(X / WaveCell) * WaveCell;
		const double Y0 = FMath::FloorToDouble(Y / WaveCell) * WaveCell;
		const float U = float((X - X0) / WaveCell);
		const float V = float((Y - Y0) / WaveCell);
		const float H00 = SmoothWave(X0, Y0, Time);
		const float H11 = SmoothWave(X0 + WaveCell, Y0 + WaveCell, Time);
		if (V >= U)
		{
			const float H01 = SmoothWave(X0, Y0 + WaveCell, Time);
			return H00 + V * (H01 - H00) + U * (H11 - H01);
		}
		const float H10 = SmoothWave(X0 + WaveCell, Y0, Time);
		return H00 + U * (H10 - H00) + V * (H11 - H10);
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
