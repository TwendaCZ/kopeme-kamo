#pragma once
#include "CoreMinimal.h"

class UProceduralMeshComponent;
class UMaterialInterface;
class USoundBase;

// Stavebnice low-poly modelu: skosene krabice, valce a koule slepene do jednoho meshe.
struct FKit
{
	TArray<FVector> V, N;
	TArray<int32> T;
	TArray<FVector2D> UV, UV1, None;
	TArray<FColor> C;

	FTransform X = FTransform::Identity;
	FLinearColor Col = FLinearColor::White;
	float Glow = 0, Metal = 0, Wind = 0;

	FKit& Paint(FLinearColor InCol, float InMetal = 0, float InGlow = 0) { Col = InCol; Metal = InMetal; Glow = InGlow; return *this; }
	FKit& At(FVector Loc = FVector::ZeroVector, FRotator Rot = FRotator::ZeroRotator) { X = FTransform(Rot, Loc); return *this; }

	FKit& Box(FVector Center, FVector Size, float Bevel = 2.f);
	FKit& Cyl(FVector Base, float R0, float R1, float H, int32 Sides = 12, bool bSmooth = true, FVector Axis = FVector::UpVector);
	FKit& Ball(FVector Center, FVector Radii, int32 Seg = 14, bool bSmooth = true);
	FKit& Rock(FVector Center, FVector Radii, int32 Seed);
	FKit& Blade(FVector Base, float W, float H, float Yaw, float Lean);
	void Tri(FVector A, FVector B, FVector D, const FVector& Inside);
	void TriN(FVector A, FVector B, FVector D, FVector NA, FVector NB, FVector ND, const FVector& Inside);
};

namespace Kop
{
	UProceduralMeshComponent* Make(AActor* Owner, USceneComponent* Parent, const FKit& Kit, FVector Loc = FVector::ZeroVector, const TCHAR* Mat = TEXT("M_Prop"));
	UMaterialInterface* Mat(const TCHAR* Name);
	bool Sfx(const UObject* Ctx, const TCHAR* Name, FVector Loc, float Vol = 1.f, float Pitch = 0.f); // false = no such sound
	float Loud();              // 0..1, chosen in the pause menu and remembered
	void SetLoud(float V);
	bool Advise();             // the adviser may be switched off by those who know the game
	void SetAdvise(bool bOn);
	bool Pretty();             // shadows, bounced light and dust in the air; off = faster on weaker computers
	void SetPretty(bool bOn);
	void ApplyPretty();
	void Sfx2D(const UObject* Ctx, const TCHAR* Name, float Vol = 1.f, float Pitch = 1.f);
	void Debris(UWorld* W, FVector Loc, FLinearColor Col, int32 Count, float Size, float Speed);
	void Puff(UWorld* W, FVector Loc, FLinearColor Col, int32 Count, float Size, float Life);

	void PickModel(FKit& K, int32 Level);
	void ClodModel(FKit& K, int32 Kind, int32 Seed); // 0 dirt, 1 iron ore, 2 coal, 3 crystal, 4 gold

	float Hash(int32 X, int32 Y, int32 Z, int32 Seed);
	float Noise(FVector P, int32 Seed);

	const FLinearColor Wood(0.30f, 0.155f, 0.065f), WoodDark(0.15f, 0.075f, 0.035f), Steel(0.42f, 0.45f, 0.48f), Dark(0.035f, 0.038f, 0.045f),
		Yellow(0.95f, 0.50f, 0.03f), Red(0.72f, 0.06f, 0.03f), Warm(1.f, 0.64f, 0.27f), Rust(0.36f, 0.12f, 0.04f), Skin(0.80f, 0.44f, 0.27f),
		Teal(0.03f, 0.32f, 0.33f), Cream(0.80f, 0.68f, 0.48f);
}
