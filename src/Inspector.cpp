#include "Inspector.h"
#include "AluHelpers.h"
#include "Config.h"

namespace
{
	// Armadura e guardada x100 no form (confirmado: Iron Cuirass = 25 no relatorio).
	constexpr float kArmorScale = 100.0f;

	std::optional<std::string> CheckCommon(RE::TESBoundObject* form)
	{
		const auto& cfg = Config::Get();
		const auto  plugin = alu::PluginOf(form);
		if (plugin.empty()) return "sem plugin de origem";
		if (alu::InList(cfg.vanillaPlugins, plugin)) return "item vanilla";
		if (alu::InList(cfg.blacklistPlugins, plugin)) return "plugin na blacklist";
		if (alu::InList(cfg.blacklistFormIds, alu::FormKey(form))) return "FormID na blacklist";

		const char*       rawName = form->GetName();
		const std::string name = rawName ? rawName : "";
		if (name.empty()) return "sem nome";

		const auto folded = alu::FoldAscii(name);
		for (auto& s : cfg.blacklistNameContains) {
			const auto p = alu::FoldAscii(s);
			if (!p.empty() && folded.find(p) != std::string::npos) {
				return "nome bloqueado (" + s + ")";
			}
		}
		return std::nullopt;
	}

	const char* WeaponTypeName(RE::WEAPON_TYPE t)
	{
		switch (t) {
		case RE::WEAPON_TYPE::kOneHandSword: return "OneHandSword";
		case RE::WEAPON_TYPE::kOneHandDagger: return "OneHandDagger";
		case RE::WEAPON_TYPE::kOneHandAxe: return "OneHandAxe";
		case RE::WEAPON_TYPE::kOneHandMace: return "OneHandMace";
		case RE::WEAPON_TYPE::kTwoHandSword: return "TwoHandSword";
		case RE::WEAPON_TYPE::kTwoHandAxe: return "TwoHandAxe";
		case RE::WEAPON_TYPE::kBow: return "Bow";
		case RE::WEAPON_TYPE::kCrossbow: return "Crossbow";
		default: return nullptr;
		}
	}
}

std::optional<std::string> inspector::CheckStructural(RE::TESObjectWEAP* w, Candidate& c, bool rejectEnchanted)
{
	if (!w) return "nulo";
	if (rejectEnchanted && w->formEnchanting) return "encantado";
	if (w->weaponData.flags.any(RE::TESObjectWEAP::Data::Flag::kNonPlayable)) return "nao jogavel";
	if (w->IsBound()) return "arma conjurada";
	if (w->IsStaff()) return "cajado";
	if (w->templateWeapon) return "tem template";

	const char* sub = WeaponTypeName(w->GetWeaponType());
	if (!sub) return "tipo de arma nao suportado";

	const char* n = w->GetName();
	c.form = w;
	c.category = Category::kWeapon;
	c.plugin = alu::PluginOf(w);
	c.name = n ? n : "";
	c.subtype = sub;
	c.stat = static_cast<float>(w->GetAttackDamage());
	return std::nullopt;
}

std::optional<std::string> inspector::CheckStructural(RE::TESObjectARMO* a, Candidate& c, bool rejectEnchanted)
{
	if (!a) return "nulo";
	if (rejectEnchanted && a->formEnchanting) return "encantado";
	if (a->formFlags & RE::TESObjectARMO::RecordFlags::kNonPlayable) return "nao jogavel";
	if (a->templateArmor) return "tem template";
	if (a->GetArmorType() == RE::BIPED_MODEL::ArmorType::kClothing) return "roupa/joia";

	using Slot = RE::BIPED_MODEL::BipedObjectSlot;
	const char* subtype = nullptr;
	if (a->HasPartOf(Slot::kBody)) subtype = "Body";
	else if (a->HasPartOf(Slot::kShield)) subtype = "Shield";
	else if (a->HasPartOf(Slot::kHead)) subtype = "Head";
	else if (a->HasPartOf(Slot::kHands)) subtype = "Hands";
	else if (a->HasPartOf(Slot::kFeet)) subtype = "Feet";
	else return "slot nao suportado";

	const char* n = a->GetName();
	c.form = a;
	c.category = Category::kArmor;
	c.plugin = alu::PluginOf(a);
	c.name = n ? n : "";
	c.subtype = subtype;
	c.stat = static_cast<float>(a->armorRating) / kArmorScale;
	return std::nullopt;
}

std::optional<std::string> inspector::Check(RE::TESObjectWEAP* w, Candidate& c)
{
	if (!w) return "nulo";
	if (auto r = CheckCommon(w)) return r;
	return CheckStructural(w, c, !Config::Get().includeEnchanted);
}

std::optional<std::string> inspector::Check(RE::TESObjectARMO* a, Candidate& c)
{
	if (!a) return "nulo";
	if (auto r = CheckCommon(a)) return r;
	return CheckStructural(a, c, !Config::Get().includeEnchanted);
}
