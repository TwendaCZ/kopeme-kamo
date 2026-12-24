// Films the trailer: -KopBot=factrailer [-Scenes=dig+line] [-FilmOut=folder]. Every frame goes to a picture, so it never stutters.
#include "Fac.h"
#include "Async/Async.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "ImageUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Engine/GameViewportClient.h"

using namespace Factory;

namespace
{
	struct FTake { const TCHAR* Name; int32 Frames; TFunction<void()> Set; TFunction<void(int32)> Go; };
	double Ease(double A) { A = FMath::Clamp(A,0.,1.); return A*A*(3-2*A); }

	// A big running factory: five lines that meet at the cutter.
	void Grand(AKopHall* H)
	{
		H->NewGame(11);
		H->bRun = true;
		Plant& P = H->P;
		P.Cash = 900000; P.Phase = 4; P.OrderIn = 9999; P.Techs[Belts] = 2; P.Techs[Machines] = 3; P.Techs[Drills] = 4; P.Techs[Drones] = 2;
		for (int Y=0; Y<High; ++Y) for (int X=15; X<Wide; ++X) if (P.Tiles[Plant::At(X,Y)].K == Rock && !(X > 23 && (Y < 4 || Y > 13))) P.Tiles[Plant::At(X,Y)] = Tile();
		auto Put = [&P](int X, int Y, Kind K, int Folder, int Set = 0, Item Ore = None)
		{
			const int I = Plant::At(X,Y);
			if (Ore) { P.Ore[I] = Ore; P.Left[I] = 9999; }
			P.Build(I,K,Folder,Set);
		};
		auto Line = [&](int Y, Item Ore, int Melt, int Press, int Join)
		{
			Put(2,Y,Extractor,0,0,Ore); Put(3,Y-1,Extractor,1,0,Ore); Put(3,Y+1,Extractor,3,0,Ore);
			for (int X=3; X<23; ++X) if (X != 8 && !(X == 13 && Press)) Put(X,Y,Belt,0);
			Put(8,Y,Furnace,0,Melt);
			if (Press) Put(13,Y,Assembler,0,Press);
			for (int J=Y; J != 9; J += Y < 9 ? 1 : -1) Put(23,J,Belt,Join);
		};
		Line(3,CopperOre,2,5,1); Line(6,IronOre,1,6,1); Line(9,Stone,3,0,0); Line(12,IronOre,1,6,3); Line(15,CopperOre,2,5,3);
		for (int X=23; X<27; ++X) Put(X,9,Belt,0);
		Put(24,8,Chest,0,DrillBit); Put(24,10,Chest,0,Charge);
		for (int X=25; X<27; ++X) { Put(X,8,Belt,0); Put(X,10,Belt,0); }
		for (int X : {6,10,14,18}) { Put(X,1,Generator,0); Put(X,17,Generator,2); }
		for (int I=1; I<NumItems; ++I) P.Store[I] = 300;
		P.Limit.fill(0);
		const int From[] = { Plant::At(18,2), Plant::At(5,14), Plant::At(18,15), Plant::At(5,2), Plant::At(17,2), Plant::At(11,14) };
		for (int J=0; J<8; ++J) P.BuyBot();
		for (int J=0; J<6; ++J) P.Assign(J,J > 3 ? Haul : Dig,From[J],Plant::At(24,J%2 ? 8 : 10),None);
		P.Assign(6,Fix,-1,-1,None); P.Assign(7,Make,-1,-1,None);
		for (int J=0; J<900; ++J)
		{
			for (Tile& T : P.Tiles) { T.Wear = 0; if (T.K == Generator) T.A = 5; }
			P.Given = {}; // the layer must not end during the shot
			P.Tick();
		}
		P.News.clear();
		H->Send();
	}
}

void AFacPC::Film(float Dt)
{
	static TArray<FTake> Takes;
	static ACameraActor* Cam = nullptr;
	static int32 At = -1, F = 0, Warm = 0, Saved = 0;
	static FString Folder;
	static bool bEnd = false;
	AFacState* G = GetWorld()->GetGameState<AFacState>();
	AKopHall* H = MyHall();
	AFacChar* C = Me();
	if (bEnd || !H || !C || !G || !H->Ready()) return;
	H->bRun = true;
	if (G->West) G->West->bRun = true;

	auto Eye = [&](FVector P, FVector Look, float Fov, float Focus = 0, int Team = 0)
	{
		const FVector O = Hall::Origin(Team);
		auto W = [&](FVector V) { return O+FVector(V.X*150,V.Y*150,V.Z); };
		Cam->SetActorLocationAndRotation(W(P),(W(Look)-W(P)).Rotation());
		UCameraComponent* K = Cam->GetCameraComponent();
		K->SetFieldOfView(Fov);
		FPostProcessSettings& S = K->PostProcessSettings;
		S.bOverride_MotionBlurAmount = true; S.MotionBlurAmount = .45f;
		S.bOverride_DepthOfFieldFstop = S.bOverride_DepthOfFieldFocalDistance = true;
		S.DepthOfFieldFstop = Focus > 0 ? 1.4f : 32;
		S.DepthOfFieldFocalDistance = Focus > 0 ? Focus : FVector::Dist(W(Look),W(P));
		// The player follows the camera, chimneys smoke only near the player.
		C->SetActorLocation(W(P)*FVector(1,1,0)+FVector(0,0,100),false,nullptr,ETeleportType::TeleportPhysics);
	};
	auto Fly = [Eye](int32 N, int32 Of, FVector A, FVector B, FVector La, FVector Lb, float Fov, float Focus = 0, int Team = 0, bool bEase = false)
	{
		const double T = bEase ? Ease(double(N)/Of) : double(N)/Of;
		Eye(FMath::Lerp(A,B,T),FMath::Lerp(La,Lb,T),Fov,Focus,Team);
	};
	auto Shoot = [&](bool bPlayer, bool bHud)
	{
		SetViewTarget(bPlayer ? (AActor*)C : (AActor*)Cam);
		C->SetActorHiddenInGame(!bPlayer);
		if (GetHUD()) GetHUD()->bShowHUD = bHud;
	};
	auto Stand = [&](double X, double Y, FRotator Look)
	{
		C->SetActorLocation(Hall::Origin(C->Side)+FVector(X*150,Y*150,100),false,nullptr,ETeleportType::TeleportPhysics);
		SetControlRotation(Look);
	};
	auto Put = [&](int X, int Y, Kind K, int D, int Set = 0) { H->P.Build(Plant::At(X,Y),K,D,Set); };

	if (At < 0)
	{
		FString Want;
		FParse::Value(FCommandLine::Get(),TEXT("Scenes="),Want);
		if (!FParse::Value(FCommandLine::Get(),TEXT("FilmOut="),Folder)) Folder = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Film"));
		Cam = GetWorld()->SpawnActor<ACameraActor>();
		Cam->GetCameraComponent()->bConstrainAspectRatio = false;
		UGameViewportClient::OnScreenshotCaptured().AddLambda([](int32 W, int32 Hi, const TArray<FColor>& Px)
		{
			if (!Takes.IsValidIndex(At)) return;
			const FString Name = Folder/FString::Printf(TEXT("%s/%04d.jpg"),Takes[At].Name,Saved++);
			Async(EAsyncExecution::ThreadPool,[Name,W,Hi,Copy = Px]() mutable
			{
				for (FColor& Q : Copy) Q.A = 255;
				FImageUtils::SaveImageByExtension(*Name,FImageView(Copy.GetData(),W,Hi,EGammaSpace::sRGB),96);
			});
		});
		At = 0;
		F = -1;
		Takes = {
			{ TEXT("hall"), 75, [] {}, [] (int32) {} }, { TEXT("dig"), 135, [] {}, [] (int32) {} }, { TEXT("drill"), 75, [] {}, [] (int32) {} },
			{ TEXT("line"), 135, [] {}, [] (int32) {} }, { TEXT("belt"), 75, [] {}, [] (int32) {} }, { TEXT("fire"), 75, [] {}, [] (int32) {} },
			{ TEXT("grand"), 135, [] {}, [] (int32) {} }, { TEXT("robot"), 75, [] {}, [] (int32) {} }, { TEXT("swarm"), 75, [] {}, [] (int32) {} },
			{ TEXT("menu"), 150, [] {}, [] (int32) {} }, { TEXT("blast"), 75, [] {}, [] (int32) {} }, { TEXT("fall"), 75, [] {}, [] (int32) {} },
			{ TEXT("west"), 135, [] {}, [] (int32) {} }, { TEXT("bit"), 45, [] {}, [] (int32) {} }, { TEXT("press"), 45, [] {}, [] (int32) {} },
			{ TEXT("feed"), 75, [] {}, [] (int32) {} }, { TEXT("out"), 135, [] {}, [] (int32) {} }, { TEXT("card"), 225, [] {}, [] (int32) {} },
		};
		if (!Want.IsEmpty())
		{
			TArray<FString> Names;
			Want.ParseIntoArray(Names,TEXT("+"));
			Takes.RemoveAll([&](const FTake& T) { return !Names.Contains(T.Name); });
		}
	}
	if (!Takes.IsValidIndex(At)) { bEnd = true; FTimerHandle T; GetWorldTimerManager().SetTimer(T,[this] { UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false); },3,false); return; }
	const FString Name = Takes[At].Name;
	const int32 Of = Takes[At].Frames;
	auto Is = [&Name](const TCHAR* S) { return Name == S; };

	if (F < 0)
	{
		// Prepare the scene, then let the picture settle.
		F = 0; Warm = 50; Saved = 0;
		CloseMenu();
		C->bFire = false; BuildKind = 0;
		G->M.Help = Joint();
		if (Is(TEXT("hall")) || Is(TEXT("dig")) || Is(TEXT("drill")) || Is(TEXT("line")) || Is(TEXT("blast")))
		{
			H->NewGame(11); H->bRun = true; H->P.Cash = 9000; H->P.OrderIn = 9999;
			if (Is(TEXT("blast"))) { H->P.Store[Charge] = 9; H->P.Seed = 4; }
		}
		else { Grand(Is(TEXT("west")) && G->West ? G->West : H); Warm = 110; } // the dust of the cleared rocks must settle
		if (Is(TEXT("swarm")))
		{
			// Everybody carries crystals.
			const int Vein[] = { Plant::At(18,2), Plant::At(18,1), Plant::At(17,2), Plant::At(19,2), Plant::At(18,3) };
			for (int J=0; J<8; ++J) H->P.Assign(J,J%3 == 2 ? Haul : Dig,Vein[J%5],Plant::At(24,8),None);
		}
		G->bSolo = !Is(TEXT("menu"));
		if (Is(TEXT("card")) || Is(TEXT("hall"))) H->P.Bots.clear();
		if (Is(TEXT("out")))
		{
			H->P.Phase = Phases-1;
			for (int I=0; I<3; ++I) H->P.Given[I] = H->P.Asks(Phases-1)[I].N;
			H->P.Given[2] = 0;
			for (int X : {24,25,26}) H->P.Tiles[Plant::At(X,9)].Load = None;
			H->P.Store[Circuit] = 0;
		}
		if (Is(TEXT("menu")))
		{
			G->M.Offers.clear();
			G->M.Offers.push_back({ 1, 1, DrillBit, 10, 0, None, 0, 700, 0 });
			G->M.Offers.push_back({ 2, 1, Motor, 20, 0, Brace, 25, 0, 0 });
			G->SendTrade();
		}
	}
	if (Is(TEXT("grand")) || Is(TEXT("robot")) || Is(TEXT("swarm")) || Is(TEXT("menu")) || Is(TEXT("belt")) || Is(TEXT("fire")) || Is(TEXT("west")) || Is(TEXT("feed")) || Is(TEXT("card")) || Is(TEXT("bit")) || Is(TEXT("press")) || Is(TEXT("fall")))
	{
		Plant& P = (Is(TEXT("west")) && G->West ? G->West : H)->P;
		for (Tile& T : P.Tiles) { T.Wear = 0; if (T.K == Generator) T.A = 5; }
		if (!Is(TEXT("menu"))) P.Given = {};
	}
	const int32 N = Warm > 0 ? 0 : F; // the camera waits at the first frame
	const bool bNow = Warm <= 0;

	if (Is(TEXT("hall"))) { Shoot(false,false); Fly(N,Of,{1.2,9.3,95},{4.2,9.5,120},{27,9.5,240},{27,9.5,250},68); }
	else if (Is(TEXT("dig")))
	{
		Shoot(true,false);
		if (!bNow || !N) Stand(2.7,8.2,FRotator(-31,38,0));
		H->P.Bag = {};
		C->bFire = bNow && N%15 == 9;
	}
	else if (Is(TEXT("drill")))
	{
		Shoot(false,false);
		Fly(N,Of,{7.6,11.4,75},{7.9,10.2,95},{4.5,9.5,105},{4.5,9.5,120},52,0);
		if (bNow && N == 8) Put(4,9,Extractor,0);
	}
	else if (Is(TEXT("line")))
	{
		Shoot(false,false);
		Fly(N,Of,{4.5,15.4,330},{12.5,15.2,390},{5.5,9.4,40},{12,9.2,40},66,0,0,true);
		if (!bNow && Warm == 49) Put(4,9,Extractor,0);
		// One piece every eighth of a second of the music.
		const int X = 5+N*2/15;
		if (bNow && (!N || N*2/15 != (N-1)*2/15))
		{
			if (X < 15) Put(X,9,X == 9 ? Furnace : X == 13 ? Assembler : Belt,0,X == 9 ? 1 : X == 13 ? 6 : 0);
			else if (X == 15) { Put(9,8,Generator,1); H->P.Ore[Plant::At(4,8)] = IronOre; H->P.Left[Plant::At(4,8)] = 300; }
			else if (X == 16) Put(4,8,Extractor,0);
			else if (X < 21) { Put(X-12,8,Belt,X == 20 ? 1 : 0); if (X == 17) Put(15,9,Belt,0); if (X == 18) Put(16,9,Belt,0); if (X == 19) Put(17,9,Belt,0); if (X == 20) Put(18,9,Chest,0); }
		}
		for (Tile& T : H->P.Tiles) if (T.K == Generator) T.A = 5;
	}
	else if (Is(TEXT("belt"))) { Shoot(false,false); Fly(N,Of,{14.4,10.35,75},{18.2,10.35,85},{16.6,9.45,45},{20.6,9.45,55},50,270); }
	else if (Is(TEXT("fire"))) { Shoot(false,false); Fly(N,Of,{5.6,10.75,120},{6.5,10.5,85},{8.3,9.5,75},{8.4,9.5,75},50,320); }
	else if (Is(TEXT("grand"))) { Shoot(false,false); Fly(N,Of,{.9,1.6,300},{10.5,6.5,415},{12,9,60},{25,9.6,120},74); }
	else if (Is(TEXT("robot")))
	{
		Shoot(false,false);
		// Right behind a robot that carries something.
		static int Who = 0; static FVector Was, To;
		if (!bNow) { Who = 0; for (int J=0; J<4; ++J) if (H->P.Bots[J].N > H->P.Bots[Who].N) Who = J; Was = FVector(H->P.Bots[Who].X+.5,H->P.Bots[Who].Y+.5,235); }
		const Bot& B = H->P.Bots[Who];
		Was = FMath::Lerp(Was,FVector(B.X+.5,B.Y+.5,225),.12);
		Eye(Was+FVector(1.5-N*.006,-1.15,-15),Was+FVector(-.25,.35,0),66);
	}
	else if (Is(TEXT("swarm"))) { Shoot(false,false); Fly(N,Of,{22.4,6.6,200},{21.2,6.2,225},{19.4,2.6,195},{18.8,2.6,195},64); }
	else if (Is(TEXT("menu")))
	{
		Shoot(true,true);
		if (!bNow || !N) Stand(10,7.6,FRotator(-9,22,0));
		if (bNow) switch (N) { case 30: OpenMenu(21); break; case 60: Shown = Motor; OpenMenu(24); break; case 90: OpenMenu(23); break; case 120: OpenMenu(20); break; }
	}
	else if (Is(TEXT("blast")))
	{
		Shoot(false,false);
		Fly(N,Of,{13.2,9.2,130},{14.1,8.4,150},{17,4.6,80},{17.4,4.2,80},66);
		if (bNow && (N == 12 || N == 20 || N == 28 || N == 36)) H->P.Blast(Plant::At(16+(N-12)/8,5-(N == 28)-(N == 36)*0));
	}
	else if (Is(TEXT("fall")))
	{
		Shoot(false,false);
		const double Shake = bNow && N > 10 && N < 45 ? 10*FMath::Exp(-(N-10)*.08) : 0;
		Eye({21.6,11.2,150+Shake*FMath::Sin(N*2.3)},{27,9.5,260+Shake*3*FMath::Sin(N*1.7)},64);
		if (bNow && N == 10) { G->M.Help.What = Brick; G->M.Help.N = 40; G->M.Help.Left = 300; G->M.Help.Pay = 900; }
	}
	else if (Is(TEXT("west"))) { Shoot(false,false); Fly(N,Of,{1.2,16.2,290},{10.5,12,410},{12,9,60},{25,9.4,120},74,0,1); }
	else if (Is(TEXT("bit"))) { Shoot(false,false); Fly(N,Of,{5.1,8.0,60},{5.2,8.3,95},{3.5,7.4,70},{3.5,7.4,90},50,300); }
	else if (Is(TEXT("press"))) { Shoot(false,false); Fly(N,Of,{16.1,7.9,120},{15.6,8.1,130},{13.5,6.5,95},{13.5,6.5,95},50,370); }
	else if (Is(TEXT("feed"))) { Shoot(false,false); Fly(N,Of,{21.2,9.5,190},{23.6,9.5,200},{27,9.5,250},{27,9.5,290},70,0,0,true); }
	else if (Is(TEXT("out")))
	{
		Shoot(false,false);
		const double In = Ease((N-40)/90.);
		Eye(FMath::Lerp(FVector(20.2,9.5,170),FVector(26.6,9.5,300),In),{29,9.5,300},FMath::Lerp(66.,52.,In));
		if (bNow && N == 28) { H->P.Given[2] = H->P.Asks(Phases-1)[2].N-1; H->P.Give(Plant::At(H->P.Head,MidY),H->P.Asks(Phases-1)[2].What); }
		if (!bNow || N < 28) H->P.Given = { H->P.Asks(Phases-1)[0].N, H->P.Asks(Phases-1)[1].N, 0 };
	}
	else if (Is(TEXT("card"))) { Shoot(false,false); Fly(N,Of,{23.7,9.5,265},{24.5,9.5,280},{27,9.5,298},{27,9.5,298},62); }
	if (Is(TEXT("out")) && MenuKind) CloseMenu();

	if (Warm-- > 0) return;
	FScreenshotRequest::RequestScreenshot(Name,true,false);
	if (++F >= Of+1) { ++At; F = -1; }
}