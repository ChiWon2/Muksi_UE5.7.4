#pragma once

#include "CoreMinimal.h"
#include "MuksiWeaponTypes.generated.h"

UENUM(BlueprintType)
enum class EMuksiWeaponTypes : uint8
{
	None,		//비수, 등등(던지기 무기)
	Sword,		//검, 도, 세검
	Spear,		//창
	Fist,		//주먹
	Blunt		// 둔기
};