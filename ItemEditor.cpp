#include "stdafx.h"
#include "ItemEditor.h"

bool pItemChanged = true;
LPBYTE Hooks::pItem;
LPVOID oItemIDRead;
void __declspec(naked) HItemIDRead()
{
	__asm	mov		dword ptr[Hooks::pItem], ecx;
	__asm	mov		pItemChanged, 1;
	__asm	jmp		oItemIDRead;
}

enum ItemStarType : UINT16
{
	Star0 = 0, Star1 = 1 << 3, Star2 = 1 << 4, Star3 = 1 << 5,
	Star4 = 1 << 6, Star5 = 1 << 9, Star6 = 1 << 10,
	StarMask = Star1 | Star2 | Star3 | Star4 | Star5 | Star6
};

const std::vector<std::pair<int, LPCSTR>> ListItemStarType =
{
	{ Star0, "0星" },{ Star1, "1星" },{ Star2, "2星" },{ Star3, "3星" },
	{ Star4, "龙锻" },{ Star5, "银精炼" },{ Star6, "金精炼" }
};

void renderItemEditorUI()
{
	using namespace Hooks;
	if (ImGui::CollapsingHeader("物品编辑") && pItem)
	{
		static ImGuiTextFilter itemFilter;
		itemFilter.Draw("筛选");
		ImGui::ListBoxFilter<UINT16>("物品", pItem + 0x10, ListItemId, itemFilter, pItemChanged);
		pItemChanged = false;

		ImGui::Separator();
		ImGui::InputScalar<UINT16>("数量", pItem + 0x12, 1, UINT16_MAX, 1);
		ImGui::InputFloatEx("重量", *(float**)(pItem + 0x04) + 0x44 / 4, 0.1f, 0.0f, 100.0f, -1);
		UINT16 itemFlags = *(UINT16*)(pItem + 0x20) & StarMask;
		if (ImGui::ComboEnum<UINT16>("品质", &itemFlags, ListItemStarType))
			*(UINT16*)(pItem + 0x20) = *(UINT16*)(pItem + 0x20) & ~StarMask | itemFlags;

		ImGui::Separator();
		if (ImGui::TreeNode("(主戒指用)"))
		{
			ImGui::ComboEnum<UINT8>("附魔1", pItem + 0x18, ListItemMaster);
			ImGui::ComboEnum<UINT8>("附魔2", pItem + 0x19, ListItemMaster);
			ImGui::InputScalar<UINT16>("威力1", pItem + 0x1A, 0, UINT16_MAX);
			ImGui::InputScalar<UINT16>("威力2", pItem + 0x1C, 0, UINT16_MAX);
			ImGui::TreePop();
		}
		if (ImGui::TreeNode("(技能戒指用)"))
		{
			ImGui::ComboEnum<UINT16>("附魔1", pItem + 0x18, ListItemEnchant);
			ImGui::ComboEnum<UINT16>("附魔2", pItem + 0x1A, ListItemEnchant);
			ImGui::TreePop();
		}
		if (ImGui::TreeNode("(BBI护甲用)"))
		{
			ImGui::ComboEnum<UINT16>("加成1", pItem + 0x1C, ListItemBonus);
			ImGui::ComboEnum<UINT16>("加成2", pItem + 0x1E, ListItemBonus);
			ImGui::TreePop();
		}
	}
}

void Hooks::ItemEditor()
{
	BYTE *pOffset;
	BYTE sig2[] = { 0x8B, 0x44, 0x24, 0x04, 0x56, 0x57, 0x8B, 0xF9, 0x85, 0xC0 };
	if (!FindSignature("ItemEditor", sig2, &pOffset))
		return;
	CreateHook("ItemEditor", pOffset, &HItemIDRead, &oItemIDRead);
	InGameUIAdd(renderItemEditorUI);
}