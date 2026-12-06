#include "Inspector.h"
#include "Config.h"
#include "Util.h"

namespace
{
	// Armadura e guardada x100 no form. Confira no relatorio se os valores "stat" parecem
	// os mesmos que aparecem no jogo (ex.: cuirass de ferro = 25).
	constexpr float kArmorScale = 100.0f;

	std::optional<std::string> CheckCommon(RE::TESBoundObject* form, bool enchanted)
	{
		const auto& cfg = Config::Get();
		const auto  plugin = util::PluginOf(form);
		if (plugin.empty()) return "sem plugin de origem";
		if (util::InList(cfg.vanillaPlugins, plugin)) return "item vanilla";
		if (util::InList(cfg.blacklistPlugins, plugin)) return "plugin na blacklist";
		if (util::InList(cfg.blacklistFormIds, util::FormKey(form))) return "FormID na blacklist";

		const char*       rawName = form->GetName();
		const std::string name = rawName ? rawName : "";
		if (name.empty()) return "sem nome";

		const auto lname = util::Lower(name);
		for (auto& s : cfg.blacklistNameContains) {
			if (!s.empty() && lname.find(util::Lower(s)) != std::string::npos) {
				return "nome bloqueado (" + s + ")";
			}
		}
		if (enchanted && !cfg.includeEnchanted) return "encantado";
		return std::nullopt;
	}

	float WeaponBaseline(RE::WEAPON_TYPE t)
	{
		switch (t) {
		case RE::WEAPON_TYPE::kOneHandSword: return 7.0f;
		case RE::WEAPON_TYPE::kOneHandDagger: return 4.0f;
		case RE::WEAPON_TYPE::kOneHandAxe: return 8.0f;
		case RE::WEAPON_TYPE::kOneHandMace: return 9.0f;
		case RE::WEAPON_TYPE::kTwoHandSword: return 11.0f;
		case RE::WEAPON_TYPE::kTwoHandAxe: return 12.0f;
		case RE::WEAPON_TYPE::kBow: return 7.0f;
		case RE::WEAPON_TYPE::kCrossbow: return 19.0f;
		default: return 0.0f;
		}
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
		default: return "Other";
		}
	}
}

std::optional<std::string> inspector::Check(RE::TESObjectWEAP* w, Candidate& c)
{
	if (!w) return "nulo";
	if (auto r = CheckCommon(w, w->formEnchanting != nullptr)) return r;

	if (w->weaponData.flags.any(RE::TESObjectWEAP::Data::Flag::kNonPlayable)) return "nao jogavel";
	if (w->IsBound()) return "arma conjurada";
	if (w->IsStaff()) return "cajado";
	if (w->templateWeapon) return "tem template";

	const auto  type = w->GetWeaponType();
	const float base = WeaponBaseline(type);
	if (base <= 0.0f) return "tipo de arma sem baseline";

	c.form = w;
	c.category = Category::kWeapon;
	c.plugin = util::PluginOf(w);
	c.name = w->GetName();
	c.subtype = WeaponTypeName(type);
	c.stat = static_cast<float>(w->GetAttackDamage());
	c.baseline = base;
	return std::nullopt;
}

std::optional<std::string> inspector::Check(RE::TESObjectARMO* a, Candidate& c)
{
	if (!a) return "nulo";
	if (auto r = CheckCommon(a, a->formEnchanting != nullptr)) return r;

	if (a->formFlags & RE::TESObjectARMO::RecordFlags::kNonPlayable) return "nao jogavel";
	if (a->templateArmor) return "tem template";
	if (a->GetArmorType() == RE::BIPED_MODEL::ArmorType::kClothing) return "roupa/joia";

	using Slot = RE::BIPED_MODEL::BipedObjectSlot;
	const char* subtype = nullptr;
	float       base = 0.0f;
	if (a->HasPartOf(Slot::kBody)) {
		subtype = "Body";
		base = 25.0f;
	} else if (a->HasPartOf(Slot::kShield)) {
		subtype = "Shield";
		base = 20.0f;
	} else if (a->HasPartOf(Slot::kHead)) {
		subtype = "Head";
		base = 15.0f;
	} else if (a->HasPartOf(Slot::kHands)) {
		subtype = "Hands";
		base = 10.0f;
	} else if (a->HasPartOf(Slot::kFeet)) {
		subtype = "Feet";
		base = 10.0f;
	} else {
		return "slot nao suportado";
	}

	c.form = a;
	c.category = Category::kArmor;
	c.plugin = util::PluginOf(a);
	c.name = a->GetName();
	c.subtype = subtype;
	c.stat = static_cast<float>(a->armorRating) / kArmorScale;
	c.baseline = base;
	return std::nullopt;
}
