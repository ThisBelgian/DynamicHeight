#include "Settings.h"

namespace
{
	std::string Trim(std::string s)
	{
		const auto ws = " \t\r\n"sv;
		s.erase(0, s.find_first_not_of(ws));
		s.erase(s.find_last_not_of(ws) + 1);
		return s;
	}

	// Lowercase, without spaces, dashes or underscores
	std::string Normalize(const std::string& s)
	{
		std::string out;
		for (const char c : s) {
			if (c != ' ' && c != '-' && c != '_' && c != '\t') {
				out += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			}
		}
		return out;
	}

	bool ParseBool(const std::string& a_value, bool& a_out)
	{
		const auto v = Normalize(a_value);
		if (v == "1" || v == "true" || v == "yes" || v == "on") {
			a_out = true;
			return true;
		}
		if (v == "0" || v == "false" || v == "no" || v == "off") {
			a_out = false;
			return true;
		}
		return false;
	}

	bool ParseFloat(const std::string& a_value, float& a_out)
	{
		try {
			std::size_t used = 0;
			const float v = std::stof(a_value, &used);
			if (used == 0 || !std::isfinite(v)) {
				return false;
			}
			a_out = v;
			return true;
		} catch (...) {
			return false;
		}
	}

	std::filesystem::path GetIniPath()
	{
		std::wstring buf(1024, L'\0');
		const auto len = REX::W32::GetModuleFileNameW(REX::W32::GetCurrentModule(), buf.data(), static_cast<std::uint32_t>(buf.size()));
		if (len > 0 && len < buf.size()) {
			buf.resize(len);
			return std::filesystem::path(buf).replace_extension(L".ini");
		}
		return L"Data/F4SE/Plugins/DynamicHeight.ini";
	}
}

void Settings::Load()
{
	// Start from defaults, so a line removed from the ini goes back to its default
	bEnabled = kDefaultEnabled;
	fMinHeight = kDefaultMinHeight;
	fHeightBuffer = kDefaultHeightBuffer;
	fHeightDiffThreshold = kDefaultHeightDiffThreshold;
	fStandingRatio = kDefaultStandingRatio;

	const auto    path = GetIniPath();
	std::ifstream file{ path };
	if (!file.is_open()) {
		REX::WARN("Ini not found at {}, using defaults", path.string());
	} else {
		REX::INFO("Reading ini: {}", path.string());
	}

	std::string line;
	bool        firstLine = true;
	while (std::getline(file, line)) {
		if (firstLine && line.size() >= 3 && line.compare(0, 3, "\xEF\xBB\xBF") == 0) {
			line.erase(0, 3);  // Notepad BOM
		}
		firstLine = false;

		line = Trim(line);
		if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[') {
			continue;
		}
		const auto eq = line.find('=');
		if (eq == std::string::npos) {
			continue;
		}
		const auto key = Normalize(Trim(line.substr(0, eq)));
		auto       value = Trim(line.substr(eq + 1));
		if (const auto c = value.find_first_of(";#"); c != std::string::npos) {
			value = Trim(value.substr(0, c));
		}

		bool ok = true;
		if (key == "benabled") {
			ok = ParseBool(value, bEnabled);
		} else if (key == "fminheight") {
			ok = ParseFloat(value, fMinHeight);
		} else if (key == "fheightbuffer") {
			ok = ParseFloat(value, fHeightBuffer);
		} else if (key == "fheightdiffthreshold") {
			ok = ParseFloat(value, fHeightDiffThreshold);
		} else if (key == "fstandingratio") {
			ok = ParseFloat(value, fStandingRatio);
		} else {
			REX::WARN("Unknown ini setting ignored: {}", line);
		}
		if (!ok) {
			REX::WARN("Could not read value in line: {}", line);
		}
	}

	fMinHeight = std::max(fMinHeight, 1.0F);
	fHeightDiffThreshold = std::max(fHeightDiffThreshold, 0.0F);
	fStandingRatio = std::clamp(fStandingRatio, 0.6F, 1.0F);

	REX::INFO("bEnabled={} fMinHeight={} fHeightBuffer={} fHeightDiffThreshold={} fStandingRatio={}",
		bEnabled, fMinHeight, fHeightBuffer, fHeightDiffThreshold, fStandingRatio);
}
