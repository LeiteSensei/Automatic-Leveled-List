#pragma once
#include "PCH.h"

namespace alu
{
	inline std::string Lower(std::string_view s)
	{
		std::string out(s);
		std::transform(out.begin(), out.end(), out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		return out;
	}

	// Minusculas e sem bytes nao-ASCII: casa "(replica)" com "(r\xC3\xA9plica)" e variacoes de encoding.
	inline std::string FoldAscii(std::string_view s)
	{
		std::string out;
		for (unsigned char ch : s) {
			if (ch < 0x80) out.push_back(static_cast<char>(std::tolower(ch)));
		}
		return out;
	}

	// Minusculas, com acentos latinos convertidos para a letra base ("couraça" -> "couraca").
	inline std::string Deaccent(std::string_view s)
	{
		static constexpr const char* kMap = "AAAAAAACEEEEIIIIDNOOOOO*OUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
		std::string out;
		for (std::size_t i = 0; i < s.size(); ++i) {
			const auto ch = static_cast<unsigned char>(s[i]);
			if (ch < 0x80) {
				out.push_back(static_cast<char>(std::tolower(ch)));
			} else {
				const bool nextIsCont = i + 1 < s.size() && (static_cast<unsigned char>(s[i + 1]) & 0xC0) == 0x80;
				if (ch == 0xC3 && nextIsCont) {
					// UTF-8 (U+00C0..U+00FF)
					const auto next = static_cast<unsigned char>(s[++i]);
					out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(kMap[next - 0x80]))));
				} else if (ch >= 0xC0 && !nextIsCont) {
					// byte unico Latin-1 / Windows-1252 (nome gravado em encoding antigo)
					out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(kMap[ch - 0xC0]))));
				}
				// demais bytes (outros caracteres UTF-8, simbolos) sao descartados
			}
		}
		return out;
	}

	inline bool IEquals(std::string_view a, std::string_view b) { return Lower(a) == Lower(b); }

	inline bool InList(const std::vector<std::string>& list, std::string_view s)
	{
		for (auto& e : list) {
			if (IEquals(e, s)) return true;
		}
		return false;
	}

	// Plugin que DEFINIU o form (o primeiro da lista de arquivos), nao o que sobrescreve.
	inline std::string PluginOf(const RE::TESForm* f)
	{
		const auto* file = f ? f->GetFile(0) : nullptr;
		return file ? std::string(file->GetFilename()) : std::string{};
	}

	// "Plugin.esp|0x00001234" (FormID local, sem o indice de load order)
	inline std::string FormKey(const RE::TESForm* f)
	{
		char buf[16];
		std::snprintf(buf, sizeof(buf), "0x%08X", static_cast<unsigned>(f->GetLocalFormID()));
		return PluginOf(f) + "|" + buf;
	}

	inline bool ParseFormKey(const std::string& key, std::string& plugin, RE::FormID& id)
	{
		const auto sep = key.find('|');
		if (sep == std::string::npos) return false;
		plugin = key.substr(0, sep);
		try {
			id = static_cast<RE::FormID>(std::stoul(key.substr(sep + 1), nullptr, 16));
		} catch (...) {
			return false;
		}
		return true;
	}
}
