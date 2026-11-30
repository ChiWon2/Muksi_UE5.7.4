#include "Navigation/NavArea_Road.h"

UNavArea_Road::UNavArea_Road()
{
	DefaultCost = 1.f;
	FixedAreaEnteringCost = 0.f;
	DrawColor = FColor(30, 130, 255);
}
