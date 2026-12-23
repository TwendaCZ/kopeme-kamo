// Samocinny test: -KopBot=host nebo -KopBot=client. V bezne hre nedela nic.
#include "Kop.h"
#include "Components/BoxComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Engine/NetDriver.h"

static FString BotRole;
static bool bRoleRead = false;

static FString OutDir() { return FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Bot")); }
static void Say(const FString& S)
{
	FFileHelper::SaveStringToFile(S + LINE_TERMINATOR, *(OutDir() / BotRole + TEXT(".txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
}
static void Shot(const TCHAR* N) { FScreenshotRequest::RequestScreenshot(OutDir() / (BotRole + TEXT("_") + N + TEXT(".png")), true, false); }

void AKopPC::BotTick(float Dt)
{
	if (!bRoleRead) { bRoleRead = true; FParse::Value(FCommandLine::Get(), TEXT("-KopBot="), BotRole); }
	if (BotRole.IsEmpty() || !FParse::Param(FCommandLine::Get(), TEXT("KopNoSave"))) return;
	BotT += Dt;
	const bool bHost = BotRole == TEXT("host");
	UKopGameInstance* GI = GetGameInstance<UKopGameInstance>();
	if (MenuKind == 3)
	{
		GI->bLan = true;
		if (BotStep == 0 && BotT > (bHost ? 3 : 12))
		{
			++BotStep;
			if (bHost) GI->Host(false); else GI->Join(TEXT("127.0.0.1"));
		}
		return;
	}
	AKopState* G = AKopState::Get(this);
	AKopChar* C = Ch();
	if (!C || !G || C->ColorIx < 0) return;
	const FMountainRun& R = G->ForSide(0);
	if (BotStep == 0)
	{
		if (bHost && G->PlayerArray.Num()<2) return;
		if (bHost) C->SetActorLocation(FVector(180,0,100));
		Shot(TEXT("spoon"));
		BotStep = 1;
		BotT = 0;
	}
	if (bHost && BotStep < 9 && BotT > BotStep)
	{
		C->ServerUse(BotStep%2 ? -1 : 0);
		if (BotStep == 1) Shot(TEXT("first"));
		++BotStep;
	}
	if (bHost && BotStep == 9 && BotT > 9)
	{
		if (R.Dug != 4 || R.Bag(C->ColorIx) != 4 || R.Cash != 0) { Say(TEXT("FAIL pickup")); BotStep=99; return; }
		C->SetActorLocation(FVector(-180,0,90));
		SetControlRotation(FRotator(0,180,0));
		C->ServerUse(0);
		Shot(TEXT("sale"));
		++BotStep;
	}
	if (bHost && BotStep == 10 && BotT > 11) { C->ServerUse(1); ++BotStep; }
	if (BotStep < 90 && R.Dug == 4 && R.Cash == 0 && !R.Dirt.Num() && R.Power() == 2)
	{
		Say(TEXT("PASS mountain"));
		Shot(TEXT("upgrade"));
		BotStep = 90;
		BotT = 0;
	}
	if (BotStep == 90 && BotT > (bHost ? 6 : 2))
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}
