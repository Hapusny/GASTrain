// D2-1：装配测试用变位刻印；放大伤害并尝试写入禁止字段

#include "Tests/C_GlyphTestVariant.h"

FGlyphConfigurationContext UC_GlyphTestVariant::PreProcessContext_Implementation(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context)
{
	//伤害允许变位修改；Cooldown/MontageRate 应被装配函数忽略
	Context.Damage *= 2.f;
	Context.Cooldown += 5.f;
	Context.MontageRate = 0.5f;
	return Context;
}
