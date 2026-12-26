// 纯 C++ 控件树公共小工具（各 UI Widget 共用）

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Styling/CoreStyle.h"

namespace GlyphUI
{
	//统一样式的文本标签（构建控件树时使用；各 Widget 的 MakeLabel / CreateLabel 均转调此处）
	inline UTextBlock* MakeLabel(UWidgetTree* Tree, const FString& Text, int32 FontSize, const FLinearColor& Color, bool bBold = false)
	{
		if (!IsValid(Tree))return nullptr;
		UTextBlock* Label = Tree->ConstructWidget<UTextBlock>();
		Label->SetText(FText::FromString(Text));
		Label->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")), FontSize));
		Label->SetColorAndOpacity(FSlateColor(Color));
		return Label;
	}
}
