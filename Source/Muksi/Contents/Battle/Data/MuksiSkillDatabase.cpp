// Fill out your copyright notice in the Description page of Project Settings.


#include "Muksi/Contents/Battle/Data/MuksiSkillDatabase.h"

#include "MuksiBattleCardDataAsset.h"
#include "Misc/DataValidation.h"

UMuksiBattleCardDataAsset* UMuksiSkillDatabase::FindSkillData(FName SkillID) const
{
	if (SkillID.IsNone())
	{
		return nullptr;
	}

	const TObjectPtr<UMuksiBattleCardDataAsset>* Found = SkillDataMap.Find(SkillID);

	return Found ? Found->Get() : nullptr;
}

bool UMuksiSkillDatabase::ContainsSkill(FName SkillID) const
{
	return IsValid(FindSkillData(SkillID));
}

TArray<UMuksiBattleCardDataAsset*> UMuksiSkillDatabase::GetAllSkills() const
{
	TArray<UMuksiBattleCardDataAsset*> Result;
	Result.Reserve(SkillDataMap.Num());

	for (const auto& Pair : SkillDataMap)
	{
		UMuksiBattleCardDataAsset* Skill = Pair.Value.Get();

		if (IsValid(Skill))
		{
			Result.Add(Skill);
		}
	}

	return Result;
}

#if WITH_EDITOR

EDataValidationResult UMuksiSkillDatabase::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = EDataValidationResult::Valid;

	TSet<const UMuksiBattleCardDataAsset*> SeenSkills;

	for (const auto& Pair : SkillDataMap)
	{
		const FName SkillID = Pair.Key;
		const UMuksiBattleCardDataAsset* Skill = Pair.Value.Get();

		if (SkillID.IsNone())
		{
			Context.AddError(FText::FromString(
				TEXT("SkillDatabase contains an empty SkillID.")
			));

			Result = EDataValidationResult::Invalid;
			continue;
		}

		if (!IsValid(Skill))
		{
			Context.AddError(FText::FromString(
				FString::Printf(
					TEXT("Skill '%s' has no DataAsset."),
					*SkillID.ToString()
				)
			));

			Result = EDataValidationResult::Invalid;
			continue;
		}

		// Database의 Key와 DataAsset의 CardID 비교
		if (Skill->CardID != SkillID)
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("SkillID mismatch: Key=%s, CardID=%s"), *SkillID.ToString(), *Skill->CardID.ToString())));
			Result = EDataValidationResult::Invalid;
		}

		// 동일한 스킬 DataAsset이 중복 등록됐는지 확인
		if (SeenSkills.Contains(Skill))
		{
			Context.AddError(FText::FromString(FString::Printf(TEXT("Duplicate Skill DataAsset: %s"), *GetNameSafe(Skill))));
			Result = EDataValidationResult::Invalid;
		}

		SeenSkills.Add(Skill);
	}

	return Result;
}

#endif