// Automation tests of the ADS bridge (GSTN.Camera.AimBridge.*). Headless: a throwaway game world, a bare APawn, no render, no net driver.

#include "Camera/GSTN_CameraAimBridge.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GSTN_CameraComponent.h"
#include "GSTN_CameraProfile.h"
#include "GSTN_CameraTags.h"
#include "Misc/AutomationTest.h"
#include "Presentation/GSTN_PrecisionAimComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace GSTNAimBridgeTest
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr float Dt = 1.f / 60.f;

	struct FWorld
	{
		UWorld* World = nullptr;

		FWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("GSTNAimBridgeTestWorld"));
			World->AddToRoot();
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
		}

		~FWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
			World->RemoveFromRoot();
		}

		APawn* SpawnPawn()
		{
			APawn* Pawn = World->SpawnActor<APawn>();
			USceneComponent* Root = NewObject<USceneComponent>(Pawn, TEXT("Root"));
			Root->SetMobility(EComponentMobility::Movable);
			Pawn->SetRootComponent(Root);
			Root->RegisterComponent();
			if (!Pawn->HasActorBegunPlay())
			{
				Pawn->DispatchBeginPlay();
			}
			return Pawn;
		}
	};
}

#define GSTN_AIMBRIDGE_TEST(Name) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGSTNAimBridgeTest_##Name, "GSTN.Camera.AimBridge." #Name, GSTNAimBridgeTest::TestFlags) \
	bool FGSTNAimBridgeTest_##Name::RunTest(const FString& Parameters)

GSTN_AIMBRIDGE_TEST(TagsFromTheReticleAndTheMove)
{
	FGameplayTagContainer None;
	FGameplayTagContainer Tags;
	UGSTN_CameraAimBridgeComponent::BuildAimCameraTags(false, true, None, Tags);
	TestTrue(TEXT("no aim, no tags"), Tags.IsEmpty());

	UGSTN_CameraAimBridgeComponent::BuildAimCameraTags(true, true, None, Tags);
	TestTrue(TEXT("the reticle toggle is the ADS: Camera.Request.Aim"), Tags.HasTagExact(GSTNCameraTags::Request_Aim));

	Tags.Reset();
	UGSTN_CameraAimBridgeComponent::BuildAimCameraTags(true, false, None, Tags);
	TestTrue(TEXT("setting off: the toggle alone keeps the view"), Tags.IsEmpty());

	FGameplayTagContainer MoveTags;
	MoveTags.AddTag(GSTNCameraTags::Request_Aim);
	UGSTN_CameraAimBridgeComponent::BuildAimCameraTags(false, false, MoveTags, Tags);
	TestTrue(TEXT("a move's view tags always pass (held throw over the shoulder)"), Tags.HasTagExact(GSTNCameraTags::Request_Aim));
	return true;
}

GSTN_AIMBRIDGE_TEST(ConvergedAimGoesThroughTheCrosshair)
{
	const FRotator Fallback(-5.f, 30.f, 0.f);
	const FRotator Aim = UGSTN_CameraAimBridgeComponent::ConvergedAim(FVector::ZeroVector, FVector(1000.0, 1000.0, 0.0), Fallback);
	TestTrue(TEXT("yaw towards the point"), FMath::IsNearlyEqual(Aim.Yaw, 45.f, 0.01f));
	TestTrue(TEXT("level"), FMath::IsNearlyEqual(Aim.Pitch, 0.f, 0.01f));
	const FRotator Same = UGSTN_CameraAimBridgeComponent::ConvergedAim(FVector(5.0, 0.0, 0.0), FVector(5.0, 1.0, 0.0), Fallback);
	TestTrue(TEXT("crosshair on the character: the fallback"), Same.Equals(Fallback));
	return true;
}

GSTN_AIMBRIDGE_TEST(ShoulderIsRightByDefault)
{
	TestEqual(TEXT("owner 2026-12-01: ADS over the character's right shoulder"), UGSTN_CameraProfile::GetDefaultProfile().Shoulder.ShoulderSide, EGSTN_ShoulderSide::Right);
	return true;
}

GSTN_AIMBRIDGE_TEST(HeldAimViewPutsTheCameraOverTheShoulder)
{
	GSTNAimBridgeTest::FWorld W;
	APawn* Pawn = W.SpawnPawn();
	UGSTN_PrecisionAimComponent* Reticle = NewObject<UGSTN_PrecisionAimComponent>(Pawn);
	Reticle->RegisterComponent();
	UGSTN_CameraComponent* Camera = NewObject<UGSTN_CameraComponent>(Pawn);
	Camera->SetupAttachment(Pawn->GetRootComponent());
	Camera->RegisterComponent();
	Camera->Activate(true);
	UGSTN_CameraAimBridgeComponent::EnsureOn(*Pawn);
	TestTrue(TEXT("one bridge per pawn"), UGSTN_CameraAimBridgeComponent::EnsureOn(*Pawn) == Pawn->FindComponentByClass<UGSTN_CameraAimBridgeComponent>());

	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		Camera->EvaluateCamera(GSTNAimBridgeTest::Dt);
	}
	TestFalse(TEXT("no aim, no Shoulder"), Camera->GetActiveModeTag().MatchesTagExact(GSTNCameraTags::Mode_Shoulder.GetTag()));

	// What GSTN_GA_HeldThrow does while the strong button is held with an object in hand (AimView = Shoulder)
	FGameplayTagContainer View;
	View.AddTag(GSTNCameraTags::Request_Aim);
	Reticle->SetHoldAimShownWithView(true, View);
	for (int32 Frame = 0; Frame < 90; ++Frame)
	{
		Camera->EvaluateCamera(GSTNAimBridgeTest::Dt);
	}
	TestTrue(TEXT("the held aim reaches the rule table through the bridge"), Camera->GetActiveModeTag().MatchesTagExact(GSTNCameraTags::Mode_Shoulder.GetTag()));
	TestTrue(TEXT("over the right shoulder"), Camera->GetShoulderSide() == EGSTN_ShoulderSide::Right);

	Reticle->SetHoldAimShown(false);
	for (int32 Frame = 0; Frame < 180; ++Frame)
	{
		Camera->EvaluateCamera(GSTNAimBridgeTest::Dt);
	}
	TestFalse(TEXT("release leaves Shoulder"), Camera->GetActiveModeTag().MatchesTagExact(GSTNCameraTags::Mode_Shoulder.GetTag()));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
