// Combat presentation, greybox readability (#141): pure rules.

#include "Presentation/GSTN_MoveReadability.h"

#include "GameplayTagContainer.h"

float FGSTN_MoveReadability::ShapeWorldRadius(const FGSTN_AttackerDebugShape& Shape)
{
	const FVector Scale = (Shape.Shape.Local * Shape.World).GetScale3D().GetAbs();
	switch (Shape.Shape.Type)
	{
	case EGSTN_ShapeType::Sphere:
		return static_cast<float>(Shape.Shape.Extent.X * Scale.GetMax());
	case EGSTN_ShapeType::Capsule:
		return static_cast<float>(Shape.Shape.Extent.X * FMath::Max(Scale.X, Scale.Y));
	case EGSTN_ShapeType::Box:
	default:
		return static_cast<float>((Shape.Shape.Extent * Scale).GetMax());
	}
}

FVector FGSTN_MoveReadability::ShapeWorldCenter(const FGSTN_AttackerDebugShape& Shape)
{
	return (Shape.Shape.Local * Shape.World).GetLocation();
}

void FGSTN_MoveReadability::TrailPoints(TConstArrayView<FGSTN_AttackerDebugShape> Shapes, const FVector& From, TArray<FGSTN_SwingTrailPoint>& OutPoints)
{
	OutPoints.Reset();
	TArray<double, TInlineAllocator<8>> Reach;
	for (const FGSTN_AttackerDebugShape& Shape : Shapes)
	{
		const FVector Center = ShapeWorldCenter(Shape);
		const double Distance = FVector::DistSquared(Center, From);
		const int32 Index = OutPoints.IndexOfByPredicate([&Shape](const FGSTN_SwingTrailPoint& Point) { return Point.TrackIndex == Shape.TrackIndex; });
		if (Index == INDEX_NONE)
		{
			OutPoints.Add({Shape.TrackIndex, Center, ShapeWorldRadius(Shape)});
			Reach.Add(Distance);
		}
		else if (Distance > Reach[Index])
		{
			// The tip of the group: the shape that reaches farthest from the body (a sword's point, not its hilt)
			OutPoints[Index].Location = Center;
			OutPoints[Index].Radius = ShapeWorldRadius(Shape);
			Reach[Index] = Distance;
		}
	}
}

bool FGSTN_MoveReadability::HasOwnTrail(TConstArrayView<FGSTN_MoveCosmeticWindow> Windows)
{
	// Cosmetic.Trail is a designer tag (Config/Tags/GSTNExamples.ini): without it no window can be a trail
	const FGameplayTag Trail = FGameplayTag::RequestGameplayTag(TEXT("Cosmetic.Trail"), false);
	if (!Trail.IsValid())
	{
		return false;
	}
	return Windows.ContainsByPredicate([&Trail](const FGSTN_MoveCosmeticWindow& Window) { return Window.CosmeticTag.MatchesTag(Trail); });
}

float FGSTN_MoveReadability::LingerOpacity(double SinceClosed, double LingerSeconds)
{
	if (SinceClosed <= 0.0)
	{
		return 1.f;
	}
	if (LingerSeconds <= 0.0 || SinceClosed >= LingerSeconds)
	{
		return 0.f;
	}
	return static_cast<float>(1.0 - SinceClosed / LingerSeconds);
}

void FGSTN_SwingTrailTracker::Update(int32 Entry, int32 RunStartFrame, TConstArrayView<int32> LiveTracks, double NowSeconds, double MemorySeconds,
	FDelta& OutDelta)
{
	OutDelta.Began.Reset();
	OutDelta.Ended.Reset();

	// Forget the runs not seen for longer than the memory
	Begun.RemoveAll([NowSeconds, MemorySeconds](const TPair<FGSTN_SwingTrailKey, double>& Item) { return NowSeconds - Item.Value > MemorySeconds; });

	const bool bRun = Entry != INDEX_NONE && RunStartFrame != INDEX_NONE;
	for (int32 Index = Active.Num() - 1; Index >= 0; --Index)
	{
		const FGSTN_SwingTrailKey& Key = Active[Index];
		const bool bSameRun = bRun && Key.Entry == Entry && Key.RunStartFrame == RunStartFrame;
		if (bSameRun && LiveTracks.Contains(Key.TrackIndex))
		{
			continue;
		}
		// The group closed while its run went on: its frames are over. The run ended or changed: the move was cut short (or corrected away)
		OutDelta.Ended.Add({Key, !bSameRun});
		Active.RemoveAt(Index);
	}
	if (!bRun)
	{
		return;
	}
	for (const int32 Track : LiveTracks)
	{
		const FGSTN_SwingTrailKey Key{Entry, RunStartFrame, Track};
		TPair<FGSTN_SwingTrailKey, double>* Seen = Begun.FindByPredicate([&Key](const TPair<FGSTN_SwingTrailKey, double>& Item) { return Item.Key == Key; });
		if (Seen)
		{
			Seen->Value = NowSeconds;
			continue;
		}
		Begun.Emplace(Key, NowSeconds);
		Active.Add(Key);
		OutDelta.Began.Add(Key);
	}
}

void FGSTN_SwingTrailTracker::EndAll(FDelta& OutDelta)
{
	OutDelta.Began.Reset();
	OutDelta.Ended.Reset();
	for (const FGSTN_SwingTrailKey& Key : Active)
	{
		OutDelta.Ended.Add({Key, true});
	}
	Active.Reset();
}
