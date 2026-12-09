#include "Navigation/RoadNavigationModifierComponent.h"

#include "Navigation/NavArea_Road.h"
#include "AI/Navigation/NavigationRelevantData.h"
#include "AI/NavigationModifier.h"
#include "NavAreas/NavArea_Default.h"

URoadNavigationModifierComponent::URoadNavigationModifierComponent()
{
	bAttachToOwnersRoot = false;
	PrimaryComponentTick.bCanEverTick = false;
	RoadAreaClass = UNavArea_Road::StaticClass();
}

void URoadNavigationModifierComponent::OnRegister()
{
	ApplyDisplayColor();
	Super::OnRegister();
}

void URoadNavigationModifierComponent::GetNavigationData(FNavigationRelevantData& Data) const
{
	if (!RoadAreaClass)
		return;
	for (const FBox& Box : BakedWorldBoxes)
	{
		FAreaNavModifier Modifier(Box, FTransform::Identity, RoadAreaClass);
		// Never repaint Null, obstacle, water, or other explicitly classified navigation areas.
		Modifier.SetAreaClassToReplace(UNavArea_Default::StaticClass());
		Data.Modifiers.Add(Modifier);
	}
}

void URoadNavigationModifierComponent::CalcAndCacheBounds() const
{
	Bounds = FBox(ForceInit);
	for (const FBox& Box : BakedWorldBoxes)
		Bounds += Box;
	if (!Bounds.IsValid)
		Bounds = FBox(FVector::ZeroVector, FVector::ZeroVector);
}

bool URoadNavigationModifierComponent::IsNavigationRelevant() const
{
	return Super::IsNavigationRelevant() && !BakedWorldBoxes.IsEmpty() && RoadAreaClass != nullptr;
}

void URoadNavigationModifierComponent::ReplaceBakedData(TArray<FBox>&& WorldBoxes, TSubclassOf<UNavArea_Road> InArea, FColor InColor)
{
	BakedWorldBoxes = MoveTemp(WorldBoxes);
	RoadAreaClass = InArea;
	RoadDisplayColor = InColor;
	ApplyDisplayColor();
	UpdateNavigationBounds();
	RefreshNavigationModifiers();
}

void URoadNavigationModifierComponent::ApplyDisplayColor()
{
	if (RoadAreaClass)
	{
		// NavMesh uses one debug color per area CLASS. Persist the selected color in the map,
		// and restore it when loaded; do not write engine config or modify a native CDO asset.
		RoadAreaClass->GetDefaultObject<UNavArea_Road>()->DrawColor = RoadDisplayColor;
	}
}
