// Links, pure core: how fast a grabbed entity's escape timer runs, from its grabber's tags.

#include "State/GSTN_LinkEscapeScale.h"

namespace
{
	struct FEscapeScaleEntry
	{
		FName Source;
		FGameplayTag Tag;
		uint8 ScaleQ = FGSTN_LinkEscapeScale::NormalQ;
	};

	TArray<FEscapeScaleEntry>& Entries()
	{
		static TArray<FEscapeScaleEntry> Instance;
		return Instance;
	}
}

uint8 FGSTN_LinkEscapeScale::Quantize(float Scale)
{
	return static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(FMath::Clamp(Scale, 0.f, 1.f) * 255.f), 0, 255));
}

void FGSTN_LinkEscapeScale::Set(FName Source, const FGameplayTag& Tag, float Scale)
{
	if (!Tag.IsValid())
	{
		return;
	}
	TArray<FEscapeScaleEntry>& List = Entries();
	FEscapeScaleEntry* Found = List.FindByPredicate([&](const FEscapeScaleEntry& Entry) { return Entry.Source == Source && Entry.Tag == Tag; });
	FEscapeScaleEntry& Entry = Found ? *Found : List.AddDefaulted_GetRef();
	Entry.Source = Source;
	Entry.Tag = Tag;
	Entry.ScaleQ = Quantize(Scale);
}

void FGSTN_LinkEscapeScale::Clear(FName Source)
{
	Entries().RemoveAll([&](const FEscapeScaleEntry& Entry) { return Entry.Source == Source; });
}

uint8 FGSTN_LinkEscapeScale::QuantizedFor(const FGameplayTagContainer& Tags)
{
	uint8 Slowest = NormalQ;
	for (const FEscapeScaleEntry& Entry : Entries())
	{
		if (Entry.ScaleQ < Slowest && Tags.HasTagExact(Entry.Tag))
		{
			Slowest = Entry.ScaleQ;
		}
	}
	return Slowest;
}

int32 FGSTN_LinkEscapeScale::DelayFrames(uint8 ScaleQ, int32 Frame)
{
	if (ScaleQ >= NormalQ)
	{
		return 0;
	}
	const int64 Lost = NormalQ - ScaleQ;
	const int64 Now = static_cast<int64>(FMath::Max(Frame, 0));
	const int64 Before = FMath::Max<int64>(Now - 1, 0);
	return static_cast<int32>((Now * Lost) / NormalQ - (Before * Lost) / NormalQ);
}
