#include "Pic.h"
#include "Brushes/SlateImageBrush.h"
#include "Engine/Texture2D.h"
#include "Hall.h"
#include "Kit.h"

using namespace Factory;

// A small renderer of its own: no lights, no camera, a clean transparent edge, and it works in every map.
static UTexture2D* Draw(const FKit& K, int32 Size)
{
	constexpr int32 SS = 3;
	const int32 W = Size*SS;
	const FVector Eye = FVector(.78,-.72,.62).GetSafeNormal(), Right = FVector::CrossProduct(FVector::UpVector,-Eye).GetSafeNormal(), Up = FVector::CrossProduct(-Eye,Right);
	const FVector Key = FVector(.35,-.75,.85).GetSafeNormal(), Back = FVector(-.6,.7,.35).GetSafeNormal(), Half = (Key+Eye).GetSafeNormal();
	FBox2D Box(ForceInit);
	TArray<FVector> At;
	At.Reserve(K.V.Num());
	for (const FVector& V : K.V) { At.Add({ FVector::DotProduct(V,Right), -FVector::DotProduct(V,Up), FVector::DotProduct(V,Eye) }); Box += FVector2D(At.Last().X,At.Last().Y); }
	const double Scale = W*.88/FMath::Max(1.,Box.GetSize().GetMax());
	const FVector2D Mid = Box.GetCenter();
	for (FVector& V : At) { V.X = (V.X-Mid.X)*Scale+W*.5; V.Y = (V.Y-Mid.Y)*Scale+W*.5; }

	TArray<FLinearColor> Px; Px.Init(FLinearColor(0,0,0,0),W*W);
	TArray<float> Deep; Deep.Init(-1e9f,W*W);
	for (int32 I=0; I+2<K.T.Num(); I+=3)
	{
		const int32 A = K.T[I], B = K.T[I+1], C = K.T[I+2];
		const FVector &P = At[A], &Q = At[B], &R = At[C];
		const double Area = (Q.X-P.X)*(R.Y-P.Y)-(Q.Y-P.Y)*(R.X-P.X);
		if (FMath::Abs(Area) < 1e-6) continue;
		const int32 X0 = FMath::Max(0,FMath::FloorToInt32(FMath::Min3(P.X,Q.X,R.X))), X1 = FMath::Min(W-1,FMath::CeilToInt32(FMath::Max3(P.X,Q.X,R.X)));
		const int32 Y0 = FMath::Max(0,FMath::FloorToInt32(FMath::Min3(P.Y,Q.Y,R.Y))), Y1 = FMath::Min(W-1,FMath::CeilToInt32(FMath::Max3(P.Y,Q.Y,R.Y)));
		const FLinearColor Paint(K.C[A].R/255.f,K.C[A].G/255.f,K.C[A].B/255.f);
		const float Glow = K.C[A].A/255.f, Metal = K.UV1[A].X;
		for (int32 Y=Y0; Y<=Y1; ++Y) for (int32 X=X0; X<=X1; ++X)
		{
			const double Sx = X+.5, Sy = Y+.5;
			const double V = ((Sx-P.X)*(R.Y-P.Y)-(Sy-P.Y)*(R.X-P.X))/Area, U = ((Q.X-P.X)*(Sy-P.Y)-(Q.Y-P.Y)*(Sx-P.X))/Area, T = 1-U-V;
			if (V < 0 || U < 0 || T < 0) continue;
			const float Z = P.Z*T+Q.Z*V+R.Z*U;
			if (Z <= Deep[Y*W+X]) continue;
			Deep[Y*W+X] = Z;
			const FVector N = (K.N[A]*T+K.N[B]*V+K.N[C]*U).GetSafeNormal();
			const float Lit = .3f+.12f*N.Z+.85f*FMath::Max(0.,FVector::DotProduct(N,Key))+.22f*FMath::Max(0.,FVector::DotProduct(N,Back));
			const float Shine = FMath::Pow(float(FMath::Max(0.,FVector::DotProduct(N,Half))),24.f)*(.06f+.5f*Metal), Rim = FMath::Pow(1.f-float(FMath::Abs(FVector::DotProduct(N,Eye))),3.f)*.09f;
			FLinearColor O = Paint*(Lit+Glow*2.2f)+FLinearColor(1.f,.95f,.86f)*(Shine+Rim);
			O.A = 1;
			Px[Y*W+X] = O;
		}
	}
	// A dark line around the shape keeps it readable on any background.
	TArray<uint8> Near; Near.Init(0,W*W);
	const int32 Line = FMath::Max(2,W/90);
	for (int32 Y=0; Y<W; ++Y) for (int32 X=0; X<W; ++X)
	{
		if (Px[Y*W+X].A == 0) continue;
		const bool bEdge = X == 0 || Y == 0 || X == W-1 || Y == W-1 || Px[Y*W+X-1].A == 0 || Px[Y*W+X+1].A == 0 || Px[(Y-1)*W+X].A == 0 || Px[(Y+1)*W+X].A == 0;
		if (!bEdge) continue;
		for (int32 J=-Line; J<=Line; ++J) for (int32 I=-Line; I<=Line; ++I)
			if (I*I+J*J <= Line*Line && X+I >= 0 && Y+J >= 0 && X+I < W && Y+J < W) Near[(Y+J)*W+X+I] = 1;
	}
	UTexture2D* Tex = UTexture2D::CreateTransient(Size,Size,PF_B8G8R8A8);
	Tex->SRGB = true;
	Tex->Filter = TF_Bilinear;
	Tex->AddToRoot();
	FColor* Out = static_cast<FColor*>(Tex->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE));
	for (int32 Y=0; Y<Size; ++Y) for (int32 X=0; X<Size; ++X)
	{
		FLinearColor Sum(0,0,0,0);
		for (int32 J=0; J<SS; ++J) for (int32 I=0; I<SS; ++I)
		{
			const int32 N = (Y*SS+J)*W+X*SS+I;
			if (Px[N].A > 0) Sum += Px[N].GetClamped();
			else if (Near[N]) Sum += FLinearColor(.006f,.012f,.012f)*.9f+FLinearColor(0,0,0,.09f);
		}
		const float A = Sum.A/(SS*SS);
		if (Sum.A > 0) Sum = Sum*(1/Sum.A);
		Sum.A = 1;
		FColor C = Sum.ToFColor(true);
		C.A = uint8(FMath::Clamp(A,0.f,1.f)*255);
		Out[Y*Size+X] = C;
	}
	Tex->GetPlatformData()->Mips[0].BulkData.Unlock();
	Tex->UpdateResource();
	return Tex;
}

static void Build(FKit& K, int32 Id)
{
	if (Id < NumItems) Hall::ItemModel(K,Id);
	else if (Id == Pic::Of(Shield) || Id == Pic::Cutter)
	{
		K.Paint(Kop::Dark*2,.4f).Cyl({-14,0,0},100,100,20,28,true,{1,0,0}).Paint(Kop::Yellow,.3f).Cyl({-6,0,0},108,108,10,28,true,{1,0,0});
		for (int J=0; J<8; ++J) K.At({14,0,0},FRotator(0,0,J*45)).Paint(Kop::Steel,.8f).Box({0,56,0},{14,78,20},3).Paint(Kop::Red,.2f).Box({6,88,0},{10,14,16},1);
		K.At().Paint(Kop::Steel,.8f).Ball({16,0,0},{22,28,28},16);
	}
	else if (Id >= Pic::Machine && Id < Pic::Machine+NumKinds) { Tile T; T.K = Kind(Id-Pic::Machine); Hall::Model(K,T); }
	else if (Id >= Pic::Robot && Id < Pic::Robot+NumJobs) Hall::BotModel(K,Id-Pic::Robot);
	else if (Id >= Pic::Site && Id < Pic::Site+Cavern) { Tile T; T.K = Relic; T.Set = Id-Pic::Site; Hall::Model(K,T); }
	else if (Id == Pic::Eye) K.Paint({.1f,.75f,.6f},.2f,.4f).Ball({0,0,0},{30,30,30},20).Paint(Kop::Dark).Cyl({14,-12,8},13,13,16,14,true,FVector(.78,-.72,.4).GetSafeNormal()).Paint(Kop::Yellow,.4f).Cyl({0,0,-6},33,33,6,24);
	else if (Id == Pic::Pickaxe) Kop::PickModel(K,2);
	else if (Id == Pic::Bulb) K.Paint({1.f,.78f,.2f},0,.6f).Ball({0,0,30},{26,26,28},18).Paint(Kop::Steel,.7f).Cyl({0,0,-14},13,13,22,14);
	else K.Paint({.95f,.55f,.06f},.6f).Cyl({-6,0,0},40,40,12,28,true,{1,-.5,.2}).Paint({.7f,.34f,.03f},.6f).Cyl({5,-5.5,2},27,27,3,24,true,{1,-.5,.2});
}

UTexture2D* Pic::Tex(int32 Id, float Size)
{
	static TMap<int32,UTexture2D*> All;
	const int32 Px = Size <= 52 ? 64 : 192, Key = Id*2+(Px > 64);
	if (UTexture2D** Old = All.Find(Key)) return *Old;
	FKit K;
	Build(K,Id);
	return All.Add(Key,K.V.Num() ? Draw(K,Px) : nullptr);
}

const FSlateBrush* Pic::Brush(int32 Id, float Size)
{
	static TMap<int32,TSharedPtr<FSlateBrush>> All;
	TSharedPtr<FSlateBrush>& B = All.FindOrAdd(Id*2+(Size > 52));
	if (!B.IsValid())
	{
		B = MakeShared<FSlateBrush>();
		B->SetResourceObject(Tex(Id,Size));
		B->ImageSize = FVector2f(Size,Size);
		B->DrawAs = B->GetResourceObject() ? ESlateBrushDrawType::Image : ESlateBrushDrawType::NoDrawType;
	}
	return B.Get();
}
