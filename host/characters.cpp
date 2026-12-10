// Custom characters: folders in custom/characters/<name>/ beside jsrf.exe, each with a character.ini.
// Assigned character IDs 24..255 in alphabetical folder order. Any omitted asset or stat falls back to the
// configured base vanilla character (Beat by default).
#include <windows.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "characters.h"
#if JET2_MOD_CHARACTERS
#include "host.h"

void HostSetPngOverride(const std::wstring * path);   // host/textures.cpp
bool HostWindowFront();                               // host/window.cpp

namespace {

namespace fs = std::filesystem;

// Mirrors g_PlayerSharedAnimsMap[24] in JSRF/Files/PlayerFileLoaders.cpp
constexpr int kVanillaSharedAnims[24] = {
	1, 0, 3, 2, 3, 2, 0, 0, 1, 3, 3, 3, 2, 1, 1, 1, 3, 5, 4, 1, 1, 3, 2, 1
};

// Mirrors g_PlayerSoundFileMap[24] in JSRF/Files/PlayerFileLoaders.cpp
constexpr int kVanillaSoundBank[24] = {
	0x0b, 0x0d, 0x0c, 0x0e, 0x11, 0x14, 0x13, 57,
	0x10, 0x0f, 0x12, 0x1b, 0x17, 0x1a, 0x19, 0x1c,
	0x18, 0x1f, 0x20, 0x1e, 0x15, 0x16, 0x21, 0x1d
};

// Maps ePLAYERCHARID (0..23) to its display/menu index (inverse of someCharIdArray[24])
constexpr int kVanillaDisplayId[24] = {
	0, 2, 1, 3, 6, 9, 8, 21, 5, 4, 7, 17, 12, 15, 14, 16, 13, 18, 22, 20, 10, 11, 23, 19
};

struct VanillaAlias {
	const char * name;
	int          id;
};

constexpr VanillaAlias kVanillaAliases[] = {
	{ "beat", 0 },
	{ "corn", 1 }, { "tab", 1 },
	{ "gum", 2 },
	{ "combo", 3 },
	{ "rhyth", 4 }, { "bis", 4 }, { "mew", 4 },
	{ "soda", 5 }, { "slate", 5 },
	{ "yoyo", 6 }, { "yo-yo", 6 },
	{ "nt3000", 7 }, { "nt-3000", 7 }, { "yoyob", 7 },
	{ "garam", 8 }, { "galam", 8 },
	{ "boogie", 9 }, { "sugar", 9 },
	{ "cube", 10 },
	{ "loveshockers", 11 }, { "lshocker", 11 },
	{ "poisonjam", 12 }, { "pjam", 12 },
	{ "noisetank", 13 }, { "ntank", 13 },
	{ "immortals", 14 }, { "immortal", 14 },
	{ "doomriders", 15 }, { "hellmets", 15 },
	{ "rapid99", 16 },
	{ "potts", 17 }, { "pots", 17 },
	{ "gouji", 18 }, { "goji", 18 },
	{ "roboy", 19 }, { "typea", 19 },
	{ "clutch", 20 },
	{ "jazz", 21 },
	{ "akumu", 22 }, { "typeb", 22 },
	{ "zerobeat", 23 }, { "zero beat", 23 },
};

struct StatBucketPreset {
	const char * name;
	float bars[7];
	CustomCharStatOverrides stats;
};

constexpr uint32_t kAllStatBits = (1u << 20) - 1u;

// The 9 custom stat buckets from docs/character-stat-buckets.md, with all 20 stat fields
// explicitly populated so cycling buckets at runtime never leaves stale fields behind.
constexpr StatBucketPreset kStatBuckets[] = {
	{
		"Velocity Demon",
		{ 0.36f, 0.40f, 0.67f, 0.65f, 1.00f, 0.82f, 0.70f },
		{ kAllStatBits, 80, 30, 8, 0.27f, 4.0f, 20.0f, 60, 0.2315f, 0.0154f, 0.0579f,
		  2.65f, 1.90f, 3.15f, 0.145f, 127, 0.08f, 1.429f, 1.065f, 0.95f, 7.5f }
	},
	{
		"Rail Rocket",
		{ 0.52f, 0.50f, 0.67f, 0.74f, 0.78f, 0.65f, 1.00f },
		{ kAllStatBits, 115, 30, 8, 0.25f, 4.5f, 20.0f, 60, 0.2315f, 0.0154f, 0.075f,
		  2.45f, 1.62f, 2.95f, 0.102f, 72, 0.10f, 1.62f, 0.880f, 0.60f, 10.0f }
	},
	{
		"Aerial Acrobat",
		{ 0.43f, 0.45f, 0.67f, 0.65f, 0.82f, 0.90f, 0.78f },
		{ kAllStatBits, 95, 30, 10, 0.27f, 4.5f, 25.0f, 70, 0.31f, 0.022f, 0.080f,
		  2.315f, 1.62f, 2.778f, 0.130f, 120, 0.10f, 1.429f, 0.880f, 0.80f, 7.5f }
	},
	{
		"Boost Junkie",
		{ 0.41f, 0.45f, 0.95f, 0.78f, 0.92f, 0.68f, 0.70f },
		{ kAllStatBits, 90, 45, 5, 0.24f, 4.5f, 20.0f, 60, 0.2315f, 0.0154f, 0.0579f,
		  2.315f, 1.45f, 3.10f, 0.135f, 91, 0.10f, 1.429f, 0.694f, 0.60f, 7.5f }
	},
	{
		"Graffiti Virtuoso",
		{ 0.48f, 0.95f, 1.00f, 1.00f, 0.68f, 0.82f, 0.70f },
		{ kAllStatBits, 105, 50, 9, 0.17f, 9.5f, 20.0f, 60, 0.2315f, 0.0154f, 0.0579f,
		  2.315f, 1.62f, 2.778f, 0.116f, 105, 0.13f, 1.429f, 0.694f, 0.60f, 7.5f }
	},
	{
		"Technical Carve",
		{ 0.50f, 0.55f, 0.67f, 0.65f, 0.80f, 1.00f, 0.72f },
		{ kAllStatBits, 110, 30, 10, 0.27f, 6.0f, 21.5f, 56, 0.28f, 0.030f, 0.0579f,
		  2.315f, 1.62f, 2.778f, 0.132f, 130, 0.16f, 1.429f, 0.694f, 0.80f, 7.5f }
	},
	{
		"Juggernaut",
		{ 1.00f, 1.00f, 0.55f, 0.60f, 0.50f, 0.35f, 0.55f },
		{ kAllStatBits, 240, 25, 12, 0.27f, 11.0f, 17.5f, 52, 0.2315f, 0.0154f, 0.0579f,
		  2.45f, 1.55f, 3.05f, 0.102f, 60, 0.10f, 1.429f, 0.324f, 0.30f, 6.0f }
	},
	{
		"Floaty Chill",
		{ 0.60f, 0.90f, 0.67f, 0.65f, 0.55f, 0.65f, 0.92f },
		{ kAllStatBits, 130, 30, 10, 0.27f, 9.0f, 23.5f, 82, 0.20f, 0.008f, 0.0579f,
		  2.315f, 1.48f, 2.778f, 0.102f, 72, 0.10f, 1.55f, 0.880f, 0.60f, 10.0f }
	},
	{
		"Pocket Rocket",
		{ 0.30f, 0.35f, 0.78f, 0.88f, 1.00f, 1.00f, 0.80f },
		{ kAllStatBits, 65, 35, 6, 0.21f, 3.5f, 22.0f, 48, 0.2315f, 0.0154f, 0.0579f,
		  2.95f, 2.10f, 3.55f, 0.21f, 140, 0.18f, 1.55f, 1.065f, 0.95f, 6.5f }
	},
};
constexpr int kStatBucketCount = (int)(sizeof(kStatBuckets) / sizeof(kStatBuckets[0]));

struct CustomOutfit {
	std::string      name;
	std::wstring     datFile;
	float            yOffset = 0.0f;
	uint32_t         trailColor = 0; // 0xFFRRGGBB, or 0 if unset
	bool             hasSprings = false;
	CustomSpringFile springs = {};
};

struct CustomCharacter {
	std::string  folderName;
	std::string  name;
	std::string  bucket;
	std::string  outfit0Name;
	int          baseId = 0;        // vanilla ePLAYERCHARID 0..23
	int          sharedAnims = -1;  // 0..5, or -1 to inherit from baseId
	int          soundBank = -1;    // 0x0B..0x21, or -1 for silent (no fallback to base voice)
	std::wstring datFile;           // optional custom .dat (model + textures)
	std::wstring binFile;           // optional custom .bin (character anims + PlayerStats)
	std::wstring sharedAnimsFile;   // optional custom shared anims .bin
	std::wstring soundsFile;        // optional custom sound bank .dat
	std::wstring iconDatFile;       // optional custom HUD charicon .dat
	std::wstring iconPngFile;       // optional custom HUD icon .png
	std::wstring portraitPngFile;   // optional custom carousel portrait .png
	float        renderScale = 1.0f;
	float        yOffset = 0.0f;
	uint32_t     trailColor = 0;    // 0xFFRRGGBB, or 0 if unset
	bool         hasSprings = false;
	CustomSpringFile springs = {};
	std::vector<CustomOutfit> outfits;
	int          activeOutfit = 0;
	bool         hasStatBar[7] = {};
	float        statBar[7] = {};
	CustomCharStatOverrides stats = {};
};

std::vector<CustomCharacter> s_chars;
bool s_started = false;

std::string Trim(std::string s) {
	size_t a = 0;
	while (a < s.size() && (unsigned char)s[a] <= ' ') a++;
	size_t b = s.size();
	while (b > a && (unsigned char)s[b - 1] <= ' ') b--;
	return s.substr(a, b - a);
}

std::string Lower(std::string s) {
	for (char & c : s) c = (char)std::tolower((unsigned char)c);
	return s;
}

std::string Compact(const std::string & s) {
	std::string out;
	out.reserve(s.size());
	for (char c : s) {
		unsigned char u = (unsigned char)c;
		if (std::isalnum(u)) out += (char)std::tolower(u);
	}
	return out;
}

uint32_t ParseHexColor(const std::string & raw) {
	std::string s = Trim(raw);
	if (s.empty()) return 0;
	if (s[0] == '#') s = s.substr(1);
	else if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) s = s.substr(2);
	if (s.size() != 6 && s.size() != 8) return 0;
	char * end = nullptr;
	unsigned long v = strtoul(s.c_str(), &end, 16);
	if (!end || *end != '\0') return 0;
	return s.size() == 6 ? (0xFF000000u | (uint32_t)(v & 0xFFFFFFu)) : (uint32_t)v;
}

int ParseVanillaCharId(const std::string & raw) {
	std::string s = Trim(raw);
	if (s.empty()) return -1;
	char * end = nullptr;
	long n = strtol(s.c_str(), &end, 10);
	if (end && *end == '\0' && n >= 0 && n < 24) return (int)n;
	std::string low = Lower(s);
	std::string cmp = Compact(s);
	for (const auto & a : kVanillaAliases) {
		if (low == a.name || cmp == Compact(a.name)) return a.id;
	}
	return -1;
}

int ParseSizeClass(const std::string & raw) {
	std::string s = Trim(raw);
	if (s.empty()) return -1;
	char * end = nullptr;
	long n = strtol(s.c_str(), &end, 10);
	if (end && *end == '\0' && n >= 0 && n < 6) return (int)n;
	std::string low = Lower(s);
	if (low == "ssizecom" || low == "s" || low == "small") return 0;
	if (low == "nsizecom" || low == "n" || low == "normal" || low == "medium") return 1;
	if (low == "lsizecom" || low == "l" || low == "large") return 2;
	if (low == "fsizecom" || low == "f" || low == "female") return 3;
	if (low == "gsizecom" || low == "g" || low == "gouji") return 4;
	if (low == "psizecom" || low == "p" || low == "potts" || low == "pots") return 5;
	return -1;
}

bool EndsWithNoCase(const std::string & s, const char * suffix) {
	size_t n = strlen(suffix);
	if (s.size() < n) return false;
	return _stricmp(s.c_str() + s.size() - n, suffix) == 0;
}

std::wstring Utf8ToWide(const std::string & s) {
	if (s.empty()) return L"";
	int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
	if (n <= 0) return L"";
	std::wstring w((size_t)n, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
	return w;
}

std::string WideToUtf8(const std::wstring & w) {
	if (w.empty()) return "";
	int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
	if (n <= 0) return "";
	std::string s((size_t)n, '\0');
	WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
	return s;
}

std::wstring ResolveModFile(const fs::path & dir, const std::string & value) {
	if (value.empty()) return L"";
	fs::path p = dir / Utf8ToWide(value);
	std::error_code ec;
	if (fs::is_regular_file(p, ec)) return p.wstring();
	return L"";
}

std::wstring AutoFindFile(const fs::path & dir, const wchar_t * filename) {
	fs::path p = dir / filename;
	std::error_code ec;
	if (fs::is_regular_file(p, ec)) return p.wstring();
	return L"";
}

float ParseBarValue(const std::string & val) {
	float v = (float)atof(val.c_str());
	// Allow either 0.0..1.0 or 0..100 percentages
	if (v > 1.5f) v /= 100.0f;
	if (v < 0.0f) v = 0.0f;
	if (v > 1.0f) v = 1.0f;
	return v;
}

bool LoadCharacterIni(const fs::path & dir, const fs::path & iniPath, CustomCharacter & c) {
	std::ifstream in(iniPath);
	if (!in) return false;
	c.folderName = WideToUtf8(dir.filename().wstring());
	c.name = c.folderName;

	std::string line;
	while (std::getline(in, line)) {
		// Strip UTF-8 BOM if present on the first line
		if (line.size() >= 3 && (unsigned char)line[0] == 0xEF && (unsigned char)line[1] == 0xBB && (unsigned char)line[2] == 0xBF)
			line.erase(0, 3);
		line = Trim(line);
		if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[') continue;
		size_t eq = line.find('=');
		if (eq == std::string::npos) continue;
		std::string key = Lower(Trim(line.substr(0, eq)));
		std::string val = Trim(line.substr(eq + 1));
		// Strip optional surrounding quotes
		if (val.size() >= 2 && ((val.front() == '"' && val.back() == '"') || (val.front() == '\'' && val.back() == '\'')))
			val = val.substr(1, val.size() - 2);
		if (val.empty()) continue;

		if (key == "name") {
			c.name = val;
		} else if (key == "bucket" || key == "stat_bucket" || key == "class") {
			c.bucket = val;
		} else if (key == "outfit_name") {
			c.outfit0Name = val;
		} else if (key == "base") {
			int id = ParseVanillaCharId(val);
			if (id >= 0) c.baseId = id;
		} else if (key == "size" || key == "size_class") {
			int sz = ParseSizeClass(val);
			if (sz >= 0) c.sharedAnims = sz;
		} else if (key == "model" || key == "dat") {
			c.datFile = ResolveModFile(dir, val);
		} else if (key == "bin" || key == "anims") {
			c.binFile = ResolveModFile(dir, val);
		} else if (key == "shared_anims") {
			c.sharedAnimsFile = ResolveModFile(dir, val);
		} else if (key == "sounds" || key == "voice") {
			std::wstring f = ResolveModFile(dir, val);
			if (!f.empty()) {
				c.soundsFile = f;
			} else {
				int id = ParseVanillaCharId(val);
				if (id >= 0) c.soundBank = kVanillaSoundBank[id];
			}
		} else if (key == "icon") {
			std::wstring f = ResolveModFile(dir, val);
			if (!f.empty()) {
				if (EndsWithNoCase(val, ".png")) c.iconPngFile = f;
				else c.iconDatFile = f;
			}
		} else if (key == "portrait") {
			c.portraitPngFile = ResolveModFile(dir, val);
		} else if (key == "scale" || key == "render_scale") {
			float s = (float)atof(val.c_str());
			if (s >= 0.25f && s <= 3.0f) c.renderScale = s;
		} else if (key == "y_offset" || key == "yoffset") {
			float y = (float)atof(val.c_str());
			if (y >= -10.0f && y <= 10.0f) c.yOffset = y;
		} else if (key == "trail_color" || key == "trailcolor" || key == "trail_colour") {
			c.trailColor = ParseHexColor(val);
		} else if (key == "bar_stamina") {
			c.hasStatBar[0] = true; c.statBar[0] = ParseBarValue(val);
		} else if (key == "bar_gstamina" || key == "bar_g_stamina") {
			c.hasStatBar[1] = true; c.statBar[1] = ParseBarValue(val);
		} else if (key == "bar_spray") {
			c.hasStatBar[2] = true; c.statBar[2] = ParseBarValue(val);
		} else if (key == "bar_graffiti") {
			c.hasStatBar[3] = true; c.statBar[3] = ParseBarValue(val);
		} else if (key == "bar_acceleration" || key == "bar_accel") {
			c.hasStatBar[4] = true; c.statBar[4] = ParseBarValue(val);
		} else if (key == "bar_cornering") {
			c.hasStatBar[5] = true; c.statBar[5] = ParseBarValue(val);
		} else if (key == "bar_grind") {
			c.hasStatBar[6] = true; c.statBar[6] = ParseBarValue(val);
		} else if (key == "max_stamina") {
			c.stats.mask |= CUSTOM_STAT_MAX_STAMINA; c.stats.maxStamina = atoi(val.c_str());
		} else if (key == "max_cans") {
			c.stats.mask |= CUSTOM_STAT_MAX_CANS; c.stats.maxCans = atoi(val.c_str());
		} else if (key == "cans_to_boost") {
			c.stats.mask |= CUSTOM_STAT_CANS_TO_BOOST; c.stats.cansToBoost = atoi(val.c_str());
		} else if (key == "spray_delay") {
			c.stats.mask |= CUSTOM_STAT_SPRAY_DELAY; c.stats.sprayDelay = (float)atof(val.c_str());
		} else if (key == "graffiti_stamina" || key == "g_stamina") {
			c.stats.mask |= CUSTOM_STAT_GRAFFITI_STAMINA; c.stats.gStamina = (float)atof(val.c_str());
		} else if (key == "jump_distance") {
			c.stats.mask |= CUSTOM_STAT_JUMP_DISTANCE; c.stats.jumpDistance = (float)atof(val.c_str());
		} else if (key == "jump_frames") {
			c.stats.mask |= CUSTOM_STAT_JUMP_FRAMES; c.stats.jumpFrames = (unsigned)atoi(val.c_str());
		} else if (key == "air_accel") {
			c.stats.mask |= CUSTOM_STAT_AIR_ACCEL; c.stats.airAccel = (float)atof(val.c_str());
		} else if (key == "air_brake") {
			c.stats.mask |= CUSTOM_STAT_AIR_BRAKE; c.stats.airBrake = (float)atof(val.c_str());
		} else if (key == "air_trick_speed") {
			c.stats.mask |= CUSTOM_STAT_AIR_TRICK_SPEED; c.stats.airTrickSpeed = (float)atof(val.c_str());
		} else if (key == "max_speed") {
			c.stats.mask |= CUSTOM_STAT_MAX_SPEED; c.stats.maxSkateSpeed = (float)atof(val.c_str());
		} else if (key == "flat_speed") {
			c.stats.mask |= CUSTOM_STAT_FLAT_SPEED; c.stats.flatSkateSpeed = (float)atof(val.c_str());
		} else if (key == "boost_speed") {
			c.stats.mask |= CUSTOM_STAT_BOOST_SPEED; c.stats.boostSpeed = (float)atof(val.c_str());
		} else if (key == "accel" || key == "acceleration") {
			c.stats.mask |= CUSTOM_STAT_ACCEL; c.stats.skateAccel = (float)atof(val.c_str());
		} else if (key == "cornering") {
			c.stats.mask |= CUSTOM_STAT_CORNERING; c.stats.cornering = atoi(val.c_str());
		} else if (key == "turn_base") {
			c.stats.mask |= CUSTOM_STAT_TURN_BASE; c.stats.turnBase = (float)atof(val.c_str());
		} else if (key == "grind_multiplier") {
			c.stats.mask |= CUSTOM_STAT_GRIND_MULTIPLIER; c.stats.grindMultiplier = (float)atof(val.c_str());
		} else if (key == "uphill_loss" || key == "uphill_speed_loss") {
			c.stats.mask |= CUSTOM_STAT_UPHILL_LOSS; c.stats.uphillSpeedLoss = (float)atof(val.c_str());
		} else if (key == "turn_spread") {
			c.stats.mask |= CUSTOM_STAT_TURN_SPREAD; c.stats.turnSpread = (float)atof(val.c_str());
		} else if (key == "rail_search_radius" || key == "rail_radius") {
			c.stats.mask |= CUSTOM_STAT_RAIL_RADIUS; c.stats.railSearchRadius = (float)atof(val.c_str());
		}
	}

	// Auto-discover conventional filenames in the mod folder if not set explicitly.
	if (c.datFile.empty()) c.datFile = AutoFindFile(dir, L"model.dat");
	if (c.binFile.empty()) c.binFile = AutoFindFile(dir, L"model.bin");
	if (c.sharedAnimsFile.empty()) c.sharedAnimsFile = AutoFindFile(dir, L"shared_anims.bin");
	if (c.soundsFile.empty() && c.soundBank < 0) c.soundsFile = AutoFindFile(dir, L"sounds.dat");
	if (c.iconDatFile.empty()) c.iconDatFile = AutoFindFile(dir, L"icon.dat");
	if (c.iconPngFile.empty()) c.iconPngFile = AutoFindFile(dir, L"icon.png");
	if (c.portraitPngFile.empty()) c.portraitPngFile = AutoFindFile(dir, L"portrait.png");
	if (c.portraitPngFile.empty() && !c.iconPngFile.empty()) c.portraitPngFile = c.iconPngFile;
	auto loadSprings = [](const std::wstring & path, CustomSpringFile & out) -> bool {
		if (path.empty()) return false;
		std::ifstream sf(fs::path(path), std::ios::binary);
		return sf && sf.read((char *)&out, sizeof(out)) &&
		       out.magic == CUSTOM_SPRING_MAGIC && out.version == 1 &&
		       out.groupCount > 0 && out.groupCount <= CUSTOM_SPRING_MAX_GROUPS;
	};
	c.hasSprings = loadSprings(AutoFindFile(dir, L"springs.bin"), c.springs);

	// Outfit 0 is the character root, followed by any subfolders in outfits/*/
	CustomOutfit baseOutfit;
	baseOutfit.name = c.outfit0Name.empty() ? "Default" : c.outfit0Name;
	baseOutfit.datFile = c.datFile;
	baseOutfit.yOffset = c.yOffset;
	baseOutfit.trailColor = c.trailColor;
	baseOutfit.hasSprings = c.hasSprings;
	baseOutfit.springs = c.springs;
	c.outfits.push_back(std::move(baseOutfit));

	fs::path outfitsDir = dir / L"outfits";
	std::error_code ec;
	if (fs::is_directory(outfitsDir, ec)) {
		std::vector<fs::path> odirs;
		for (const auto & e : fs::directory_iterator(outfitsDir, ec)) {
			if (e.is_directory(ec)) odirs.push_back(e.path());
		}
		std::sort(odirs.begin(), odirs.end());
		for (const fs::path & od : odirs) {
			std::wstring odat = AutoFindFile(od, L"model.dat");
			if (odat.empty()) continue;
			CustomOutfit o;
			o.name = WideToUtf8(od.filename().wstring());
			o.datFile = odat;
			o.yOffset = c.yOffset;
			o.trailColor = c.trailColor;
			o.hasSprings = loadSprings(AutoFindFile(od, L"springs.bin"), o.springs);
			fs::path oini = od / L"outfit.ini";
			if (std::ifstream oi(oini); oi) {
				std::string ol;
				while (std::getline(oi, ol)) {
					ol = Trim(ol);
					if (ol.empty() || ol[0] == '#' || ol[0] == ';') continue;
					size_t oeq = ol.find('=');
					if (oeq == std::string::npos) continue;
					std::string ok = Lower(Trim(ol.substr(0, oeq)));
					std::string ov = Trim(ol.substr(oeq + 1));
					if (ok == "name" && !ov.empty()) o.name = ov;
					else if (ok == "y_offset" || ok == "yoffset") {
						float y = (float)atof(ov.c_str());
						if (y >= -10.0f && y <= 10.0f) o.yOffset = y;
					} else if (ok == "trail_color" || ok == "trailcolor" || ok == "trail_colour") {
						uint32_t tc = ParseHexColor(ov);
						if (tc) o.trailColor = tc;
					}
				}
			}
			c.outfits.push_back(std::move(o));
		}
	}

	return true;
}

const CustomCharacter * GetChar(int charId) {
	int idx = charId - CUSTOM_CHAR_BASE_ID;
	if (idx < 0 || idx >= (int)s_chars.size()) return nullptr;
	return &s_chars[idx];
}

void Start() {
	if (s_started) return;
	s_started = true;
	wchar_t exe[MAX_PATH];
	GetModuleFileNameW(nullptr, exe, MAX_PATH);
	fs::path root = fs::path(exe).parent_path() / L"custom" / L"characters";
	std::error_code ec;
	if (!fs::is_directory(root, ec)) return;

	std::vector<fs::path> dirs;
	for (const auto & entry : fs::directory_iterator(root, ec)) {
		if (entry.is_directory(ec)) dirs.push_back(entry.path());
	}
	std::sort(dirs.begin(), dirs.end());

	for (const fs::path & dir : dirs) {
		if ((int)s_chars.size() >= CUSTOM_CHAR_MAX) break;
		fs::path ini = dir / L"character.ini";
		if (!fs::is_regular_file(ini, ec)) continue;
		CustomCharacter c;
		if (LoadCharacterIni(dir, ini, c)) {
			int id = CUSTOM_CHAR_BASE_ID + (int)s_chars.size();
			HostLog("custom character %d: \"%s\" (base=%d, dat=%d, bin=%d, shared=%d, sounds=%d, icon=%d, portrait=%d)",
			        id, c.name.c_str(), c.baseId, !c.datFile.empty(), !c.binFile.empty(),
			        !c.sharedAnimsFile.empty(), !c.soundsFile.empty(),
			        !c.iconDatFile.empty() || !c.iconPngFile.empty(), !c.portraitPngFile.empty());
			s_chars.push_back(std::move(c));
		}
	}
	if (!s_chars.empty()) {
		HostLog("custom characters: %d loaded", (int)s_chars.size());
	}
}

}  // namespace

void HostCustomCharsStart() {
	Start();
}

// Translates "D:\$custom\char\<idx>\<kind>" for host/files.cpp.
std::wstring HostCustomCharFile(const char * subpath) {
	if (!s_started) Start();
	char * end = nullptr;
	long idx = strtol(subpath, &end, 10);
	if (!end || (*end != '\\' && *end != '/') || idx < 0 || idx >= (long)s_chars.size()) return L"";
	const char * kind = end + 1;
	const CustomCharacter & c = s_chars[idx];
	if (!_stricmp(kind, "dat")) {
		if (!c.outfits.empty() && c.activeOutfit >= 0 && c.activeOutfit < (int)c.outfits.size())
			return c.outfits[c.activeOutfit].datFile;
		return c.datFile;
	}
	if (!_stricmp(kind, "bin")) return c.binFile;
	if (!_stricmp(kind, "shared")) return c.sharedAnimsFile;
	if (!_stricmp(kind, "sounds")) return c.soundsFile;
	if (!_stricmp(kind, "icon")) return c.iconDatFile;
	return L"";
}

extern "C" {

int HostCustomCharCount(void) {
	if (!s_started) Start();
	return (int)s_chars.size();
}

int HostCustomCharExists(int charId) {
	if (!s_started) Start();
	return GetChar(charId) != nullptr ? 1 : 0;
}

int HostCustomCharBaseId(int charId) {
	const CustomCharacter * c = GetChar(charId);
	return c ? c->baseId : 0;
}

int HostCustomCharBaseDisplayId(int charId) {
	int base = HostCustomCharBaseId(charId);
	return (base >= 0 && base < 24) ? kVanillaDisplayId[base] : 0;
}

const char * HostCustomCharName(int charId) {
	const CustomCharacter * c = GetChar(charId);
	return c ? c->name.c_str() : "";
}

const char * HostCustomCharBucket(int charId) {
	const CustomCharacter * c = GetChar(charId);
	return c ? c->bucket.c_str() : "";
}

int HostCustomCharCycleBucket(int charId, int delta) {
	int idx = charId - CUSTOM_CHAR_BASE_ID;
	if (idx < 0 || idx >= (int)s_chars.size()) return -1;
	CustomCharacter & c = s_chars[idx];
	int cur = -1;
	std::string curCmp = Compact(c.bucket);
	for (int i = 0; i < kStatBucketCount; i++) {
		if (curCmp == Compact(kStatBuckets[i].name)) {
			cur = i;
			break;
		}
	}
	int next = (cur < 0) ? (delta >= 0 ? 0 : kStatBucketCount - 1)
	                     : ((cur + delta) % kStatBucketCount + kStatBucketCount) % kStatBucketCount;
	const StatBucketPreset & p = kStatBuckets[next];
	c.bucket = p.name;
	c.stats = p.stats;
	for (int i = 0; i < 7; i++) {
		c.hasStatBar[i] = true;
		c.statBar[i] = p.bars[i];
	}
	HostLog("custom character %d (%s): stat bucket -> %s", charId, c.name.c_str(), p.name);
	return next;
}

int HostCustomCharPollBucketDelta(void) {
	static bool prevK = false, prevL = false;
	bool front = HostWindowFront();
	bool downK = front && (GetAsyncKeyState('K') & 0x8000) != 0;
	bool downL = front && (GetAsyncKeyState('L') & 0x8000) != 0;
	int delta = 0;
	if (downK && !prevK) delta = -1;
	else if (downL && !prevL) delta = 1;
	prevK = downK;
	prevL = downL;
	return delta;
}

int HostCustomCharSharedAnimsId(int charId) {
	const CustomCharacter * c = GetChar(charId);
	if (!c) return 1;
	if (!c->sharedAnimsFile.empty()) return CUSTOM_CHAR_SHARED_ANIM_MIN + (charId - CUSTOM_CHAR_BASE_ID);
	if (c->sharedAnims >= 0 && c->sharedAnims < 6) return c->sharedAnims;
	return kVanillaSharedAnims[c->baseId];
}

int HostCustomCharSharedAnimsPath(int animsId, char * path, int size) {
	int idx = animsId - CUSTOM_CHAR_SHARED_ANIM_MIN;
	if (idx < 0 || idx >= (int)s_chars.size() || s_chars[idx].sharedAnimsFile.empty()) return 0;
	snprintf(path, size, "D:\\$custom\\char\\%d\\shared", idx);
	return 1;
}

int HostCustomCharBinPath(int charId, char * path, int size) {
	const CustomCharacter * c = GetChar(charId);
	if (!c || c->binFile.empty()) return 0;
	snprintf(path, size, "D:\\$custom\\char\\%d\\bin", charId - CUSTOM_CHAR_BASE_ID);
	return 1;
}

int HostCustomCharDatPath(int charId, char * path, int size) {
	const CustomCharacter * c = GetChar(charId);
	if (!c || c->datFile.empty()) return 0;
	snprintf(path, size, "D:\\$custom\\char\\%d\\dat", charId - CUSTOM_CHAR_BASE_ID);
	return 1;
}

int HostCustomCharSoundBankId(int charId) {
	const CustomCharacter * c = GetChar(charId);
	if (!c) return -1;
	if (!c->soundsFile.empty()) return CUSTOM_CHAR_SOUND_BANK_MIN + (charId - CUSTOM_CHAR_BASE_ID);
	if (c->soundBank >= 0) return c->soundBank;
	// Leave characters without a voice bank silent rather than falling back to the base character's voice.
	return -1;
}

int HostCustomCharSoundPath(int bankId, char * path, int size) {
	int idx = bankId - CUSTOM_CHAR_SOUND_BANK_MIN;
	if (idx < 0 || idx >= (int)s_chars.size() || s_chars[idx].soundsFile.empty()) return 0;
	snprintf(path, size, "D:\\$custom\\char\\%d\\sounds", idx);
	return 1;
}

int HostCustomCharBaseSoundBank(int bankId) {
	int idx = bankId - CUSTOM_CHAR_SOUND_BANK_MIN;
	if (idx < 0 || idx >= (int)s_chars.size()) return kVanillaSoundBank[0];
	const CustomCharacter & c = s_chars[idx];
	return c.soundBank >= 0 ? c.soundBank : kVanillaSoundBank[c.baseId];
}

int HostCustomCharIconId(int charId) {
	const CustomCharacter * c = GetChar(charId);
	if (!c || c->iconDatFile.empty()) return -1;
	return CUSTOM_CHAR_ICON_MIN + (charId - CUSTOM_CHAR_BASE_ID);
}

int HostCustomCharIconDatPath(int iconId, char * path, int size) {
	int idx = iconId - CUSTOM_CHAR_ICON_MIN;
	if (idx < 0 || idx >= (int)s_chars.size() || s_chars[idx].iconDatFile.empty()) return 0;
	snprintf(path, size, "D:\\$custom\\char\\%d\\icon", idx);
	return 1;
}

void HostCustomCharBeginPortrait(int charId) {
	const CustomCharacter * c = GetChar(charId);
	HostSetPngOverride(c && !c->portraitPngFile.empty() ? &c->portraitPngFile : nullptr);
}

void HostCustomCharEndPortrait(void) {
	HostSetPngOverride(nullptr);
}

void HostCustomCharBeginIcon(int charId) {
	const CustomCharacter * c = GetChar(charId);
	HostSetPngOverride(c && !c->iconPngFile.empty() ? &c->iconPngFile : nullptr);
}

void HostCustomCharEndIcon(void) {
	HostSetPngOverride(nullptr);
}

int HostCustomCharStatBar(int charId, int statIndex, float * out) {
	const CustomCharacter * c = GetChar(charId);
	if (!c || statIndex < 0 || statIndex >= 7 || !c->hasStatBar[statIndex]) return 0;
	if (out) *out = c->statBar[statIndex];
	return 1;
}

int HostCustomCharGetStatOverrides(int charId, CustomCharStatOverrides * out) {
	const CustomCharacter * c = GetChar(charId);
	if (!c || c->stats.mask == 0) return 0;
	if (out) *out = c->stats;
	return 1;
}

float HostCustomCharScale(int charId) {
	const CustomCharacter * c = GetChar(charId);
	return c ? c->renderScale : 1.0f;
}

float HostCustomCharYOffset(int charId) {
	const CustomCharacter * c = GetChar(charId);
	if (!c) return 0.0f;
	if (!c->outfits.empty() && c->activeOutfit >= 0 && c->activeOutfit < (int)c->outfits.size())
		return c->outfits[c->activeOutfit].yOffset;
	return c->yOffset;
}

unsigned int HostCustomCharTrailColor(int charId) {
	const CustomCharacter * c = GetChar(charId);
	if (!c) return 0;
	if (!c->outfits.empty() && c->activeOutfit >= 0 && c->activeOutfit < (int)c->outfits.size()) {
		if (c->outfits[c->activeOutfit].trailColor != 0)
			return c->outfits[c->activeOutfit].trailColor;
	}
	return c->trailColor;
}

const CustomSpringFile * HostCustomCharSprings(int charId) {
	const CustomCharacter * c = GetChar(charId);
	if (!c) return nullptr;
	if (!c->outfits.empty() && c->activeOutfit >= 0 && c->activeOutfit < (int)c->outfits.size()) {
		const CustomOutfit & o = c->outfits[c->activeOutfit];
		return o.hasSprings ? &o.springs : nullptr;
	}
	return c->hasSprings ? &c->springs : nullptr;
}

int HostCustomCharOutfitCount(int charId) {
	const CustomCharacter * c = GetChar(charId);
	return c ? (int)c->outfits.size() : 0;
}

int HostCustomCharGetOutfit(int charId) {
	const CustomCharacter * c = GetChar(charId);
	return c ? c->activeOutfit : 0;
}

const char * HostCustomCharOutfitName(int charId) {
	const CustomCharacter * c = GetChar(charId);
	if (!c || c->outfits.empty()) return "";
	int idx = (c->activeOutfit >= 0 && c->activeOutfit < (int)c->outfits.size()) ? c->activeOutfit : 0;
	return c->outfits[idx].name.c_str();
}

int HostCustomCharCycleOutfit(int charId, int delta) {
	int idx = charId - CUSTOM_CHAR_BASE_ID;
	if (idx < 0 || idx >= (int)s_chars.size()) return 0;
	CustomCharacter & c = s_chars[idx];
	int n = (int)c.outfits.size();
	if (n <= 1) return 0;
	c.activeOutfit = ((c.activeOutfit + delta) % n + n) % n;
	HostLog("custom character %d (%s): outfit %d/%d (%s)", charId, c.name.c_str(), c.activeOutfit + 1, n, c.outfits[c.activeOutfit].name.c_str());
	return c.activeOutfit;
}

int HostCustomCharResolveName(const char * name) {
	if (!name || !*name) return -1;
	if (!s_started) Start();
	int vanilla = ParseVanillaCharId(name);
	if (vanilla >= 0) return vanilla;
	std::string low = Lower(Trim(name));
	std::string cmp = Compact(name);
	for (size_t i = 0; i < s_chars.size(); i++) {
		if (Lower(s_chars[i].name) == low || Lower(s_chars[i].folderName) == low ||
		    Compact(s_chars[i].name) == cmp || Compact(s_chars[i].folderName) == cmp) {
			return CUSTOM_CHAR_BASE_ID + (int)i;
		}
	}
	return -1;
}

}
#endif
