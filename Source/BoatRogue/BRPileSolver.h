// BRPileSolver.h
// Drops trash pieces onto a pile and lets each one tip, roll and slide downhill until it is
// really resting on something (or falls into the water). Works on the models' real triangles.
#pragma once

#include "CoreMinimal.h"

class FBRPileSolver
{
public:
	static constexpr float Cell = 3.f;   // grid resolution, in game units
	static constexpr int32 Grid = 320;   // cells per side
	static constexpr float Empty = -100000.f;

	FBRPileSolver()
	{
		Top.Init(Empty, Grid * Grid);
		Owner.Init(-1, Grid * Grid);
		Lo.Init(-Empty, Grid * Grid);
		Hi.Init(Empty, Grid * Grid);
	}

	// Verts are scaled and centered on the middle of the piece. Returns false if no resting place was found.
	bool Place(const TArray<FVector>& Verts, const TArray<int32>& Indices, int32 PieceIndex, float FloatZ, float PileRadius,
	           FRandomStream& S, FVector& OutPos, FQuat& OutRot, TArray<int32>& OutTouching)
	{
		float Reach = 0.f;
		for (const FVector& V : Verts) Reach = FMath::Max(Reach, float(V.Size()));

		for (int32 Try = 0; Try < 12; ++Try)
		{
			// Pick a drop point: often on or beside an existing piece, otherwise anywhere in the pile
			double X = 0.0, Y = 0.0;
			if (Spots.Num() > 0 && S.FRand() < 0.6f)
			{
				const FVector Near = Spots[S.RandRange(0, Spots.Num() - 1)];
				X = Near.X + S.FRandRange(-Reach, Reach);
				Y = Near.Y + S.FRandRange(-Reach, Reach);
			}
			else
			{
				const float A = S.FRandRange(0.f, 2.f * PI);
				const float D = FMath::Sqrt(S.FRand()) * FMath::Max(0.f, PileRadius - Reach);
				X = FMath::Cos(A) * D;
				Y = FMath::Sin(A) * D;
			}
			if (!Inside(X, Y, Reach, PileRadius)) continue;

			FQuat Rot(FVector(0.0, 0.0, 1.0), S.FRandRange(0.f, 2.f * PI));
			float Z = 0.f;
			if (!Drop(Verts, Indices, X, Y, Rot, FloatZ, Z)) continue;

			// Settle: keep any small tip or slide that lowers the piece, like gravity would
			if (Z > FloatZ + 0.5f)
			{
				float Energy = Z;
				float Step = 1.f;
				int32 Misses = 0;
				for (int32 i = 0; i < 260 && Z > FloatZ + 0.5f; ++i)
				{
					const double NX = X + S.FRandRange(-10.f, 10.f) * Step;
					const double NY = Y + S.FRandRange(-10.f, 10.f) * Step;
					const float AxisAngle = S.FRandRange(0.f, 2.f * PI);
					const FQuat Tip(FVector(FMath::Cos(AxisAngle), FMath::Sin(AxisAngle), 0.0), S.FRandRange(-0.3f, 0.3f) * Step);
					const FQuat NRot = (Tip * Rot).GetNormalized();

					const float UpZ = float(NRot.RotateVector(FVector(0.0, 0.0, 1.0)).Z);
					float NZ = 0.f;
					const bool bOk = UpZ > 0.6f && Inside(NX, NY, Reach, PileRadius) && Drop(Verts, Indices, NX, NY, NRot, FloatZ, NZ);
					const float NEnergy = NZ + (1.f - UpZ) * 8.f; // slightly prefers lying flat
					if (bOk && NEnergy < Energy - 0.05f)
					{
						X = NX; Y = NY; Rot = NRot; Z = NZ; Energy = NEnergy;
						Misses = 0;
					}
					else if (++Misses >= 14)
					{
						if (Step < 0.1f) break; // nothing lowers it any more: it is at rest
						Step *= 0.5f;
						Misses = 0;
					}
				}
			}
			if (Z - FloatZ > 130.f) continue; // no towers

			// Final pose: what does it touch, and is its middle held up from more than one side?
			Drop(Verts, Indices, X, Y, Rot, FloatZ, Z);
			OutTouching.Reset();
			double MinX = 1e9, MaxX = -1e9, MinY = 1e9, MaxY = -1e9;
			for (int32 C : Used)
			{
				if (Top[C] <= Empty || Top[C] - Lo[C] < Z - 2.f) continue;
				OutTouching.AddUnique(Owner[C]);
				const double CX = (C % Grid - Grid / 2 + 0.5) * Cell - X;
				const double CY = (C / Grid - Grid / 2 + 0.5) * Cell - Y;
				MinX = FMath::Min(MinX, CX); MaxX = FMath::Max(MaxX, CX);
				MinY = FMath::Min(MinY, CY); MaxY = FMath::Max(MaxY, CY);
			}
			if (Z > FloatZ + 0.5f)
			{
				const double Slack = Cell;
				if (MinX > Slack || MaxX < -Slack || MinY > Slack || MaxY < -Slack) continue;
				if (FMath::Max(MaxX - MinX, MaxY - MinY) < Reach * 0.5f) continue; // balancing on a point
			}

			for (int32 C : Used)
			{
				if (Hi[C] + Z > Top[C]) { Top[C] = Hi[C] + Z; Owner[C] = PieceIndex; }
			}
			OutPos = FVector(X, Y, Z);
			OutRot = Rot;
			Spots.Add(OutPos);
			return true;
		}
		return false;
	}

private:
	TArray<float> Top;      // highest point of the pile in each cell
	TArray<int32> Owner;    // which piece that point belongs to
	TArray<float> Lo, Hi;   // underside and top of the piece being tested
	TArray<int32> Used;     // cells the tested piece covers
	TArray<FVector> Posed;
	TArray<FVector> Spots;

	static bool Inside(double X, double Y, float Reach, float PileRadius)
	{
		return FMath::Sqrt(X * X + Y * Y) + Reach * 0.6 <= PileRadius;
	}

	static int32 CellOf(double V) { return FMath::FloorToInt(float(V / Cell)) + Grid / 2; }

	void Sample(int32 CX, int32 CY, float Z)
	{
		const int32 C = CY * Grid + CX;
		if (Hi[C] <= Empty) Used.Add(C);
		Lo[C] = FMath::Min(Lo[C], Z);
		Hi[C] = FMath::Max(Hi[C], Z);
	}

	// Finds how low the piece can sit in this pose. False if it doesn't fit on the grid.
	bool Drop(const TArray<FVector>& Verts, const TArray<int32>& Indices, double X, double Y, const FQuat& Rot, float FloatZ, float& OutZ)
	{
		for (int32 C : Used) { Lo[C] = -Empty; Hi[C] = Empty; }
		Used.Reset();
		Posed.Reset();
		const double Limit = (Grid / 2 - 2) * Cell;
		for (const FVector& V : Verts)
		{
			const FVector P = Rot.RotateVector(V) + FVector(X, Y, 0.0);
			if (FMath::Abs(P.X) > Limit || FMath::Abs(P.Y) > Limit) return false;
			Posed.Add(P);
		}

		for (int32 T = 0; T + 2 < Indices.Num(); T += 3)
		{
			const FVector P[3] = { Posed[Indices[T]], Posed[Indices[T + 1]], Posed[Indices[T + 2]] };
			for (int32 E = 0; E < 3; ++E) // edges, so thin pieces are never missed
			{
				const FVector A = P[E];
				const FVector D = P[(E + 1) % 3] - A;
				const int32 Steps = FMath::Max(1, FMath::CeilToInt(float(FMath::Sqrt(D.X * D.X + D.Y * D.Y)) / (Cell * 0.7f)));
				for (int32 K = 0; K <= Steps; ++K)
				{
					const FVector Q = A + D * (double(K) / Steps);
					Sample(CellOf(Q.X), CellOf(Q.Y), float(Q.Z));
				}
			}
			const double Den = (P[1].Y - P[2].Y) * (P[0].X - P[2].X) + (P[2].X - P[1].X) * (P[0].Y - P[2].Y);
			if (FMath::Abs(Den) < 0.001) continue; // seen edge-on
			const int32 X0 = CellOf(FMath::Min3(P[0].X, P[1].X, P[2].X)), X1 = CellOf(FMath::Max3(P[0].X, P[1].X, P[2].X));
			const int32 Y0 = CellOf(FMath::Min3(P[0].Y, P[1].Y, P[2].Y)), Y1 = CellOf(FMath::Max3(P[0].Y, P[1].Y, P[2].Y));
			for (int32 CY = Y0; CY <= Y1; ++CY)
			{
				for (int32 CX = X0; CX <= X1; ++CX)
				{
					const double WX = (CX - Grid / 2 + 0.5) * Cell - P[2].X;
					const double WY = (CY - Grid / 2 + 0.5) * Cell - P[2].Y;
					const double W0 = ((P[1].Y - P[2].Y) * WX + (P[2].X - P[1].X) * WY) / Den;
					const double W1 = ((P[2].Y - P[0].Y) * WX + (P[0].X - P[2].X) * WY) / Den;
					const double W2 = 1.0 - W0 - W1;
					if (W0 < 0.0 || W1 < 0.0 || W2 < 0.0) continue;
					Sample(CX, CY, float(W0 * P[0].Z + W1 * P[1].Z + W2 * P[2].Z));
				}
			}
		}

		OutZ = FloatZ;
		for (int32 C : Used)
		{
			if (Top[C] > Empty) OutZ = FMath::Max(OutZ, Top[C] - Lo[C] - 1.f); // 1 unit of contact hides hairline gaps
		}
		return true;
	}
};
