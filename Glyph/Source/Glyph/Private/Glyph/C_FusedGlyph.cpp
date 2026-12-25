// D2-3：融合刻印。主源本位 + 副源变位；放变位时主源、副源两套变位都生效。

#include "Glyph/C_FusedGlyph.h"

FGlyphConfigurationContext UC_FusedGlyph::PreProcessContext_Implementation(EGlyphType BaseGlyphType, FGlyphConfigurationContext Context)
{
	//融合对象作为变位时：融合单元 1、2 的变位按顺序应用
	if (IsValid(MainGlyph))
	{
		Context = MainGlyph->PreProcessContext(BaseGlyphType, Context);
	}
	if (IsValid(SecondaryGlyph))
	{
		Context = SecondaryGlyph->PreProcessContext(BaseGlyphType, Context);
	}
	return Context;
}
