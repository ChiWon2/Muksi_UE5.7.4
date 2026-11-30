// Fill out your copyright notice in the Description page of Project Settings.


#include "Muksi/Widgets/Battle/StatPanel/CardInfo/EffectRichTextBlock.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Muksi/Contents/Battle/StatusEffect/StatusEffectDefinitionDataAsset.h"
#include "Muksi/Widgets/Battle/Popup/EffectDescriptionPopup.h"
#include "Subsystems/MuksiStatusEffectDataSubsystem.h"


void UEffectRichTextBlock::ShowEffectDescriptionByHover(FName EffectID, const FEffectKeywordStyle& EffectStyle)
{
	UStatusEffectDefinitionDataAsset* Definition =
		FindStatusEffectDefinition(EffectID);

	if (!Definition)
	{
		return;
	}

	EnsureEffectDescriptionPopup();

	if (!EffectDescriptionPopup)
	{
		return;
	}

	const FVector2D MousePosition =
		UWidgetLayoutLibrary::GetMousePositionOnViewport(this);

	EffectDescriptionPopup->ShowByHover(
		EffectID,
		Definition->DisplayName,
		Definition->Description,
		EffectStyle.IconBrush,
		MousePosition
	);
}

void UEffectRichTextBlock::HideEffectDescriptionByHover()
{
	if (!EffectDescriptionPopup)
	{
		return;
	}

	EffectDescriptionPopup->HideByHover();
}

void UEffectRichTextBlock::ReleaseSlateResources(bool bReleaseChildren)
{
	if (EffectDescriptionPopup)
	{
		EffectDescriptionPopup->RemoveFromParent();
		EffectDescriptionPopup = nullptr;
	}
	Super::ReleaseSlateResources(bReleaseChildren);
}




UStatusEffectDefinitionDataAsset* UEffectRichTextBlock::FindStatusEffectDefinition(FName EffectID) const
{
	UMuksiStatusEffectDataSubsystem* DataSubsystem = UMuksiStatusEffectDataSubsystem::Get(this);

	if (!DataSubsystem)
	{
		return nullptr;
	}

	return DataSubsystem->FindDefinition(EffectID);
}

void UEffectRichTextBlock::EnsureEffectDescriptionPopup()
{
	if (EffectDescriptionPopup)
	{
		return;
	}

	if (!EffectDescriptionPopupClass)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT(
				"[EffectRichTextBlock] "
				"EffectDescriptionPopupClass is null."
			)
		);

		return;
	}

	APlayerController* PlayerController = GetOwningPlayer();

	if (!PlayerController)
	{
		return;
	}

	EffectDescriptionPopup = CreateWidget<UEffectDescriptionPopup>(PlayerController, EffectDescriptionPopupClass);

	if (!EffectDescriptionPopup)
	{
		return;
	}

	EffectDescriptionPopup->AddToViewport(1000);
}
