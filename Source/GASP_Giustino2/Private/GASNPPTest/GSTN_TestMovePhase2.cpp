#include "GASNPPTest/GSTN_TestMovePhase2.h"

#include "Abilities/GameplayAbility.h"
#include "Abilities/GSTN_GA_StanceBase.h"
#include "Abilities/NpAbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Kits/GSTN_MoveDefinition.h"
#include "NativeGameplayTags.h"
#include "Simulation/GSTN_CombatSimComponent.h"
#include "Timeline/GSTN_CombatTimeline.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(GSTN_TestMovePhase2)

namespace GSTNTestMovePhase2
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_ChargeFrames, "Move.Param.ChargeFrames", "Test charge graph: frames of a full charge");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Param_FullChargeDamageMul, "Move.Param.FullChargeDamageMul", "Test charge graph: damage multiplier of a full charge");

	const FName PhaseCarica(TEXT("Carica"));
	const FName PhaseRilascio(TEXT("Rilascio"));
	const FName PhaseRilascioPieno(TEXT("RilascioPieno"));
	const FName VarCharged(TEXT("Charged"));
	const FName VarDamagePct(TEXT("DamagePct"));
	const FName VarReleased(TEXT("Released"));
}

UGSTN_GA_TestCharge::UGSTN_GA_TestCharge(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	// A host: it plays the move's phases itself and decides when it ends
	bPlayTimelineOnActivation = false;
	bEndWhenTimelineInterrupted = true;
}

void UGSTN_GA_TestCharge::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	using namespace GSTNTestMovePhase2;
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	if (IsActive() && PlayPhase(PhaseCarica) != EGSTN_TimelineStartRefusal::None)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	}
}

void UGSTN_GA_TestCharge::OnSimulationTick(const FAbilitySystemTimeStep& TimeStep)
{
	using namespace GSTNTestMovePhase2;
	Super::OnSimulationTick(TimeStep);
	const UNpAbilitySystemComponent* AbilitySystem = GetNpAbilitySystemComponent();
	const UGSTN_CombatSimComponent* Combat = GetCombatComponent();
	if (!IsActive() || !Combat || !AbilitySystem || AbilitySystem->GetIsRestoringFrame())
	{
		return;
	}
	if (GetMoveVariable(VarReleased) == 0)
	{
		const int32 Full = FMath::RoundToInt(GetMoveParam(Param_ChargeFrames, 30.f));
		const int32 Button = GetActivationContext().Button;
		const bool bHeld = Button != INDEX_NONE && Combat->IsCommandButtonHeld(Button);
		const int32 Charged = GetMoveVariable(VarCharged);
		if (bHeld && Charged < Full)
		{
			SetMoveVariable(VarCharged, Charged + 1);
			return;
		}
		const bool bFull = Charged >= Full;
		SetMoveVariable(VarReleased, 1);
		if (bFull)
		{
			SetMoveVariable(VarDamagePct, FMath::RoundToInt(GetMoveParam(Param_FullChargeDamageMul, 1.f) * 100.f));
		}
		PlayPhase(bFull ? PhaseRilascioPieno : PhaseRilascio);
		return;
	}
	// The release phase ended (completed): the move is over. A cut one ended the ability already (End When Timeline Interrupted)
	if (!HasTimelineStarted())
	{
		EndAbility(GetCurrentAbilitySpecHandle(), GetCurrentActorInfo(), GetCurrentActivationInfo(), true, false);
	}
}

bool UGSTN_TestMovePhase2Library::FillPhaseTimeline(UGSTN_CombatTimeline* Timeline, int32 TotalFrames, UAnimMontage* Montage)
{
	if (!Timeline)
	{
		return false;
	}
	FGSTN_CombatTimelineData Data;
	Data.TotalFrames = TotalFrames;
	Data.FirstActionableFrame = FMath::Max(TotalFrames - 4, 1);
	Data.OverrideFrames = 2;
	Data.Montage = Montage;
	FString Old;
	FString New;
	FGSTN_CombatTimelineData::StaticStruct()->ExportText(Old, &Timeline->Data, nullptr, nullptr, PPF_None, nullptr);
	FGSTN_CombatTimelineData::StaticStruct()->ExportText(New, &Data, nullptr, nullptr, PPF_None, nullptr);
	if (Old == New)
	{
		return false;
	}
	Timeline->Modify();
	Timeline->Data = MoveTemp(Data);
	Timeline->MarkPackageDirty();
	return true;
}

namespace
{
	/** Writes Wanted into Move when its exported text differs (so a rerun on an up-to-date asset saves nothing) */
	bool WriteMove(UGSTN_MoveDefinition* Move, const TFunctionRef<void(UGSTN_MoveDefinition&)>& Fill)
	{
		UGSTN_MoveDefinition* Wanted = NewObject<UGSTN_MoveDefinition>(GetTransientPackage());
		Fill(*Wanted);
		bool bSame = true;
		for (TFieldIterator<FProperty> It(UGSTN_MoveDefinition::StaticClass()); It; ++It)
		{
			if (It->HasAnyPropertyFlags(CPF_Edit) && !It->Identical_InContainer(Move, Wanted))
			{
				bSame = false;
				break;
			}
		}
		if (bSame)
		{
			return false;
		}
		Move->Modify();
		Fill(*Move);
		Move->MarkPackageDirty();
		return true;
	}

	FGSTN_MoveVariant& OneVariant(UGSTN_MoveDefinition& Move, UGSTN_CombatTimeline* Main)
	{
		Move.Variants.Reset();
		FGSTN_MoveVariant& Variant = Move.Variants.AddDefaulted_GetRef();
		Variant.Label = TEXT("v1");
		Variant.Timeline = Main;
		Variant.Note = TEXT("Test content (move-as-asset phase 2)");
		Move.ActiveVariant = TEXT("v1");
		return Variant;
	}
}

bool UGSTN_TestMovePhase2Library::FillChargeMove(UGSTN_MoveDefinition* Move, TSubclassOf<UGameplayAbility> Behaviour, UGSTN_CombatTimeline* Main,
	UGSTN_CombatTimeline* Carica, UGSTN_CombatTimeline* Rilascio, UGSTN_CombatTimeline* RilascioPieno, float ChargeFrames, float FullChargeDamageMul)
{
	using namespace GSTNTestMovePhase2;
	if (!Move || !Behaviour || !Main || !Carica || !Rilascio || !RilascioPieno)
	{
		return false;
	}
	return WriteMove(Move, [&](UGSTN_MoveDefinition& Out)
	{
		Out.Kind = EGSTN_MoveKind::Phased;
		Out.Behaviour = TSoftClassPtr<UGameplayAbility>(Behaviour.Get());
		FGSTN_MoveVariant& Variant = OneVariant(Out, Main);
		Variant.Phases.Reset();
		Variant.Phases.Add(PhaseCarica, Carica);
		Variant.Phases.Add(PhaseRilascio, Rilascio);
		Variant.Phases.Add(PhaseRilascioPieno, RilascioPieno);
		Out.Parameters.Reset();
		Out.Parameters.Add(Param_ChargeFrames, ChargeFrames);
		Out.Parameters.Add(Param_FullChargeDamageMul, FullChargeDamageMul);
		Out.Variables.Reset();
		auto AddVariable = [&Out](FName Name, EGSTN_MoveVariableType Type, int32 Default)
		{
			FGSTN_MoveVariableDecl& Variable = Out.Variables.AddDefaulted_GetRef();
			Variable.Name = Name;
			Variable.Type = Type;
			Variable.DefaultValue = Default;
		};
		AddVariable(VarCharged, EGSTN_MoveVariableType::Int, 0);
		AddVariable(VarDamagePct, EGSTN_MoveVariableType::Int, 100);
		AddVariable(VarReleased, EGSTN_MoveVariableType::Bool, 0);
	});
}

bool UGSTN_TestMovePhase2Library::FillStanceMove(UGSTN_MoveDefinition* Move, UGSTN_CombatTimeline* Main, UGSTN_CombatTimeline* Entra, UGSTN_CombatTimeline* Loop,
	FGameplayTag CounterCommand, UGSTN_MoveDefinition* Counter, int32 MaxFrames)
{
	if (!Move || !Main || !Entra || !Loop || !Counter || !CounterCommand.IsValid())
	{
		return false;
	}
	return WriteMove(Move, [&](UGSTN_MoveDefinition& Out)
	{
		Out.Kind = EGSTN_MoveKind::Stance;
		Out.Behaviour = TSoftClassPtr<UGameplayAbility>(UGSTN_GA_StanceBase::StaticClass());
		FGSTN_MoveVariant& Variant = OneVariant(Out, Main);
		Variant.Phases.Reset();
		Variant.Phases.Add(TEXT("Entra"), Entra);
		Variant.Phases.Add(TEXT("Loop"), Loop);
		Out.StanceEnterPhase = TEXT("Entra");
		Out.StanceLoopPhase = TEXT("Loop");
		Out.StanceMoves.Reset();
		FGSTN_AbilityBinding& Row = Out.StanceMoves.AddDefaulted_GetRef();
		Row.Command = CounterCommand;
		Row.Move = Counter;
		Out.StanceMaxFrames = MaxFrames;
		Out.bStanceExitOnRelease = true;
		Out.bStanceExitWhenHit = true;
	});
}

bool UGSTN_TestMovePhase2Library::FillSimpleMove(UGSTN_MoveDefinition* Move, TSubclassOf<UGameplayAbility> Behaviour, UGSTN_CombatTimeline* Timeline)
{
	if (!Move || !Timeline)
	{
		return false;
	}
	return WriteMove(Move, [&](UGSTN_MoveDefinition& Out)
	{
		Out.Kind = Behaviour ? EGSTN_MoveKind::WithGraph : EGSTN_MoveKind::Data;
		Out.Behaviour = Behaviour ? TSoftClassPtr<UGameplayAbility>(Behaviour.Get()) : TSoftClassPtr<UGameplayAbility>();
		OneVariant(Out, Timeline);
	});
}
