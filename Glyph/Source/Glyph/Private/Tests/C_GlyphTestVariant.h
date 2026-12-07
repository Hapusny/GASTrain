// D2-1：装配测试用变位刻印；放大伤害并尝试写入禁止字段

#pragma once

#include "CoreMinimal.h"
#include "Glyph/C_GlyphBase.h"
#include "C_GlyphTestVariant.generated.h"

UCLASS()
class UC_GlyphTestVariant : public UC_GlyphBase
{
	GENERATED_BODY()

public:
	virtual FGlyphConfigurationContext PreProcessContext_Implementation(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context) override;
};
