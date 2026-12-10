/* JSRF PC port: JSRF/Core/CustomCharacters.hpp
Game-side interface to the host's custom character registry (host/characters.cpp).
Custom characters occupy IDs 24..255 (CUSTOM_CHAR_BASE_ID .. 255). For custom characters,
the ePLAYERCHARID and the menu/display index are identical (identity mapping).
*/
#ifndef JSRF_CUSTOMCHARACTERS_HPP
#define JSRF_CUSTOMCHARACTERS_HPP

#ifndef JET2_MOD_CHARACTERS
#define JET2_MOD_CHARACTERS 0
#endif

#define CUSTOM_CHAR_BASE_ID         24
#define CUSTOM_CHAR_MAX             232
#define CUSTOM_CHAR_SHARED_ANIM_MIN 100
#define CUSTOM_CHAR_ICON_MIN        100
#define CUSTOM_CHAR_SOUND_BANK_MIN  1000
#define CUSTOM_SPRING_MAGIC         0x47525053u
#define CUSTOM_SPRING_MAX_GROUPS    10
#define CUSTOM_SPRING_MAX_BONES     19

struct CustomSpringBone {
	int          parentIdx;
	unsigned int parentBodyBone;
	float        bindPos[3];
	float        restDir[3];
	float        length;
	float        gravity;
	float        damping;
	float        stiffness;
};

struct CustomSpringGroup {
	unsigned int     boneCount;
	CustomSpringBone bones[CUSTOM_SPRING_MAX_BONES];
};

struct CustomSpringFile {
	unsigned int      magic;
	unsigned int      version;
	unsigned int      groupCount;
	CustomSpringGroup groups[CUSTOM_SPRING_MAX_GROUPS];
};

enum CustomStatBit {
	CUSTOM_STAT_MAX_STAMINA      = 1u << 0,
	CUSTOM_STAT_MAX_CANS         = 1u << 1,
	CUSTOM_STAT_CANS_TO_BOOST    = 1u << 2,
	CUSTOM_STAT_SPRAY_DELAY      = 1u << 3,
	CUSTOM_STAT_GRAFFITI_STAMINA = 1u << 4,
	CUSTOM_STAT_JUMP_DISTANCE    = 1u << 5,
	CUSTOM_STAT_JUMP_FRAMES      = 1u << 6,
	CUSTOM_STAT_AIR_ACCEL        = 1u << 7,
	CUSTOM_STAT_AIR_BRAKE        = 1u << 8,
	CUSTOM_STAT_AIR_TRICK_SPEED  = 1u << 9,
	CUSTOM_STAT_MAX_SPEED        = 1u << 10,
	CUSTOM_STAT_FLAT_SPEED       = 1u << 11,
	CUSTOM_STAT_BOOST_SPEED      = 1u << 12,
	CUSTOM_STAT_ACCEL            = 1u << 13,
	CUSTOM_STAT_CORNERING        = 1u << 14,
	CUSTOM_STAT_TURN_BASE        = 1u << 15,
	CUSTOM_STAT_GRIND_MULTIPLIER = 1u << 16,
	CUSTOM_STAT_UPHILL_LOSS      = 1u << 17,
	CUSTOM_STAT_TURN_SPREAD      = 1u << 18,
	CUSTOM_STAT_RAIL_RADIUS      = 1u << 19,
};

struct CustomCharStatOverrides {
	unsigned int mask;
	int          maxStamina;
	int          maxCans;
	int          cansToBoost;
	float        sprayDelay;
	float        gStamina;
	float        jumpDistance;
	unsigned int jumpFrames;
	float        airAccel;
	float        airBrake;
	float        airTrickSpeed;
	float        maxSkateSpeed;
	float        flatSkateSpeed;
	float        boostSpeed;
	float        skateAccel;
	int          cornering;
	float        turnBase;
	float        grindMultiplier;
	float        uphillSpeedLoss;
	float        turnSpread;
	float        railSearchRadius;
};

#if JET2_MOD_CHARACTERS
extern "C" {
int          HostCustomCharCount(void);
int          HostCustomCharExists(int charId);
int          HostCustomCharBaseId(int charId);
int          HostCustomCharBaseDisplayId(int charId);
const char * HostCustomCharName(int charId);
const char * HostCustomCharBucket(int charId);
int          HostCustomCharCycleBucket(int charId, int delta);
int          HostCustomCharPollBucketDelta(void);

int          HostCustomCharSharedAnimsId(int charId);
int          HostCustomCharSharedAnimsPath(int animsId, char * path, int size);
int          HostCustomCharBinPath(int charId, char * path, int size);
int          HostCustomCharDatPath(int charId, char * path, int size);

int          HostCustomCharSoundBankId(int charId);
int          HostCustomCharSoundPath(int bankId, char * path, int size);
int          HostCustomCharBaseSoundBank(int bankId);

int          HostCustomCharIconId(int charId);
int          HostCustomCharIconDatPath(int iconId, char * path, int size);

void         HostCustomCharBeginPortrait(int charId);
void         HostCustomCharEndPortrait(void);
void         HostCustomCharBeginIcon(int charId);
void         HostCustomCharEndIcon(void);

int          HostCustomCharStatBar(int charId, int statIndex, float * out);
int          HostCustomCharGetStatOverrides(int charId, CustomCharStatOverrides * out);
float        HostCustomCharScale(int charId);
float        HostCustomCharYOffset(int charId);
unsigned int HostCustomCharTrailColor(int charId);
const CustomSpringFile * HostCustomCharSprings(int charId);
int          HostCustomCharOutfitCount(int charId);
int          HostCustomCharGetOutfit(int charId);
const char * HostCustomCharOutfitName(int charId);
int          HostCustomCharCycleOutfit(int charId, int delta);
}
#else
inline int          HostCustomCharCount(void) { return 0; }
inline int          HostCustomCharExists(int) { return 0; }
inline int          HostCustomCharBaseId(int) { return 0; }
inline int          HostCustomCharBaseDisplayId(int) { return 0; }
inline const char * HostCustomCharName(int) { return ""; }
inline const char * HostCustomCharBucket(int) { return ""; }
inline int          HostCustomCharCycleBucket(int, int) { return -1; }
inline int          HostCustomCharPollBucketDelta(void) { return 0; }
inline int          HostCustomCharSharedAnimsId(int) { return 1; }
inline int          HostCustomCharSharedAnimsPath(int, char *, int) { return 0; }
inline int          HostCustomCharBinPath(int, char *, int) { return 0; }
inline int          HostCustomCharDatPath(int, char *, int) { return 0; }
inline int          HostCustomCharSoundBankId(int) { return 0x0B; }
inline int          HostCustomCharSoundPath(int, char *, int) { return 0; }
inline int          HostCustomCharBaseSoundBank(int) { return 0x0B; }
inline int          HostCustomCharIconId(int) { return -1; }
inline int          HostCustomCharIconDatPath(int, char *, int) { return 0; }
inline void         HostCustomCharBeginPortrait(int) {}
inline void         HostCustomCharEndPortrait(void) {}
inline void         HostCustomCharBeginIcon(int) {}
inline void         HostCustomCharEndIcon(void) {}
inline int          HostCustomCharStatBar(int, int, float *) { return 0; }
inline int          HostCustomCharGetStatOverrides(int, CustomCharStatOverrides *) { return 0; }
inline float        HostCustomCharScale(int) { return 1.0f; }
inline float        HostCustomCharYOffset(int) { return 0.0f; }
inline unsigned int HostCustomCharTrailColor(int) { return 0; }
inline const CustomSpringFile * HostCustomCharSprings(int) { return 0; }
inline int          HostCustomCharOutfitCount(int) { return 0; }
inline int          HostCustomCharGetOutfit(int) { return 0; }
inline const char * HostCustomCharOutfitName(int) { return ""; }
inline int          HostCustomCharCycleOutfit(int, int) { return 0; }
#endif

#endif
