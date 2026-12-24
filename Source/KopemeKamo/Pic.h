// Pictures of goods, machines and robots for the menus and the screen, drawn from the very same models that stand in the hall.
#pragma once
#include "CoreMinimal.h"
#include "Factory.h"

class UTexture2D;
struct FSlateBrush;

namespace Pic
{
	// Goods have their own number, the rest starts higher.
	enum : int32 { Machine = 100, Robot = 200, Coin = 300, Cutter, Pickaxe, Bulb, Eye, Site = 400 }; // Site + what was found
	inline int32 Of(Factory::Kind K) { return Machine + K; }
	inline int32 Bot(int Job) { return Robot + Job; }
	UTexture2D* Tex(int32 Id, float Size);
	const FSlateBrush* Brush(int32 Id, float Size);
}
