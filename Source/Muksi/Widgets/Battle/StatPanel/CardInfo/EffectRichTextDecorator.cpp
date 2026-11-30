// Fill out your copyright notice in the Description page of Project Settings.


#include "Muksi/Widgets/Battle/StatPanel/CardInfo/EffectRichTextDecorator.h"

#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Muksi/Widgets/Battle/StatPanel/CardInfo/EffectKeywordButton.h"
#include "Muksi/Widgets/Battle/StatPanel/CardInfo/EffectRichTextBlock.h"
#include "Muksi/Contents/Battle/StatusEffect/StatusEffectDefinitionDataAsset.h"
#include "Engine/Texture2D.h"


FEffectRichTextDecorator::FEffectRichTextDecorator(
	URichTextBlock* InOwner,
	const UEffectRichTextDecorator* InDecorator)
	: FRichTextDecorator(InOwner)
	, OwnerRichTextBlock(InOwner)
	, DecoratorObject(InDecorator)
{
}

bool FEffectRichTextDecorator::Supports(const FTextRunParseResults& RunParseResult, const FString& Text) const
{
	return RunParseResult.Name.Equals(
		TEXT("Effect"),
		ESearchCase::IgnoreCase
	);
}

TSharedPtr<SWidget>
FEffectRichTextDecorator::CreateDecoratorWidget(
	const FTextRunInfo& RunInfo,
	const FTextBlockStyle& DefaultTextStyle) const
{
	const FString* EffectId =
		RunInfo.MetaData.Find(TEXT("id"));

	if (!EffectId)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Effect 태그에 id가 없습니다.")
		);

		return SNew(STextBlock)
			.Text(RunInfo.Content)
			.TextStyle(&DefaultTextStyle);
	}
	
	

	const FString EffectIdString = *EffectId;
	const FName EffectName(*EffectId);

	/*const FEffectKeywordStyle* KeywordStyle = nullptr;
	float IconScale = 1.0f;

	if (const UEffectRichTextBlock* EffectRichTextBlock =
		Cast<UEffectRichTextBlock>(OwnerRichTextBlock.Get()))
	{
		KeywordStyle = EffectRichTextBlock->KeywordStyles.Find(EffectName);
		
		IconScale = EffectRichTextBlock->GetEffectIconScale();
	}*/
	
	const UEffectRichTextBlock* EffectRichTextBlock =
	Cast<UEffectRichTextBlock>(OwnerRichTextBlock.Get());

	const FEffectKeywordStyle* KeywordStyle = nullptr;

	float IconScale = 1.0f;

	FEffectKeywordStyle ResolvedStyle;

	bool bHasIcon = false;

	if (EffectRichTextBlock)
	{
		IconScale = EffectRichTextBlock->GetEffectIconScale();

		// 기존에 개별 지정한 스타일이 있으면 우선 사용
		KeywordStyle =
			EffectRichTextBlock->KeywordStyles.Find(EffectName);

		if (KeywordStyle)
		{
			ResolvedStyle = *KeywordStyle;
			bHasIcon = true;
		}
		else
		{
			// 공통 Registry에서 StatusEffect 검색
			UStatusEffectDefinitionDataAsset* Definition =
				EffectRichTextBlock->FindStatusEffectDefinition(
					EffectName
				);

			if (Definition)
			{
				UTexture2D* IconTexture =
					Definition->Icon.LoadSynchronous();

				if (IconTexture)
				{
					ResolvedStyle.IconBrush.SetResourceObject(
						IconTexture
					);

					ResolvedStyle.IconBrush.DrawAs =
						ESlateBrushDrawType::Image;

					// 공통 기본 아이콘 크기
					ResolvedStyle.IconBrush.ImageSize =
						FVector2D(32.0f, 32.0f);

					bHasIcon = true;
				}
			}
		}
	}
	

	TWeakObjectPtr<UEffectRichTextBlock> WeakEffectRichTextBlock = Cast<UEffectRichTextBlock>(OwnerRichTextBlock.Get());
	

	/*const FEffectKeywordStyle EffectStyleCopy =
		KeywordStyle
			? *KeywordStyle
			: FEffectKeywordStyle();*/
	
	const FEffectKeywordStyle EffectStyleCopy = ResolvedStyle;

	return SNew(SEffectKeywordButton)
		.EffectId(EffectIdString)
		.DisplayText(RunInfo.Content)
		.IconBrush(
			bHasIcon
				? &EffectStyleCopy.IconBrush
				: nullptr
		)
		.ButtonStyle(
			KeywordStyle
				? &KeywordStyle->ButtonStyle
				: nullptr
		)
		.IconScale(IconScale)
		.OnEffectClicked(
			FOnEffectKeywordClicked::CreateLambda(
				[
					WeakEffectRichTextBlock,
					EffectName,
					EffectStyleCopy
				](const FString& ClickedEffectId)
				{
					if (UEffectRichTextBlock* RichTextBlock =
						WeakEffectRichTextBlock.Get())
					{
						RichTextBlock->ShowEffectDescriptionByHover(
							EffectName,
							EffectStyleCopy
						);
					}
				}
			)
		).OnEffectHovered(
		FOnEffectKeywordHovered::CreateLambda(
			[
				WeakEffectRichTextBlock,
				EffectName,
				EffectStyleCopy
			](const FString&)
			{
				if (UEffectRichTextBlock* RichTextBlock =
					WeakEffectRichTextBlock.Get())
				{
					if (RichTextBlock->IsHoverPopupEnabled())
					{
						RichTextBlock->ShowEffectDescriptionByHover(
							EffectName,
							EffectStyleCopy
						);
					}
				}
			}
		)
	).OnEffectUnhovered(
		FOnEffectKeywordUnhovered::CreateLambda(
			[WeakEffectRichTextBlock]()
			{
				if (UEffectRichTextBlock* RichTextBlock =
					WeakEffectRichTextBlock.Get())
				{
					/*if (!RichTextBlock->IsHoverPopupEnabled())
					{
						return;
					}*/

					RichTextBlock->HideEffectDescriptionByHover();
				}
			}
		)
	);
}


TSharedPtr<ITextDecorator>
UEffectRichTextDecorator::CreateDecorator(
	URichTextBlock* InOwner)
{
	return MakeShared<FEffectRichTextDecorator>(
		InOwner,
		this
	);
}