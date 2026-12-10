#pragma once
#include <stdint.h>

#ifndef JET2_MOD_CHARACTERS
#define JET2_MOD_CHARACTERS 0
#endif

// Custom character modding framework (host/characters.cpp).
// Custom characters live in custom/characters/<folder>/ beside jsrf.exe, each with a character.ini.
// They are assigned character IDs starting at 24 (up to 255).

#define CUSTOM_CHAR_BASE_ID         24
#define CUSTOM_CHAR_MAX             232
#define CUSTOM_CHAR_SHARED_ANIM_MIN 100
#define CUSTOM_CHAR_ICON_MIN        100
#define CUSTOM_CHAR_SOUND_BANK_MIN  1000
#define CUSTOM_SPRING_MAGIC         0x47525053u
#define CUSTOM_SPRING_MAX_GROUPS    10
#define CUSTOM_SPRING_MAX_BONES     19

struct CustomSpringBone {
	int          parentIdx;      // -1 for chain root (anchored to parentBodyBone), else 0..boneCount-1
	unsigned int parentBodyBone; // 0..19 JSRF skeleton bone (used when parentIdx == -1)
	float        bindPos[3];     // bone world position in character bind space
	float        restDir[3];     // unit vector from bone to child in bind space
	float        length;         // distance to parent bone in bind space
	float        gravity;        // vertical acceleration per 60 Hz frame (negative = down)
	float        damping;        // velocity retention per 60 Hz frame (0..1)
	float        stiffness;      // pull toward animated rest pose per 60 Hz frame (0..1)
};

struct CustomSpringGroup {
	unsigned int     boneCount;  // 1..CUSTOM_SPRING_MAX_BONES (matches section7Models[g]->matrixCount)
	CustomSpringBone bones[CUSTOM_SPRING_MAX_BONES];
};

struct CustomSpringFile {
	unsigned int      magic;
	unsigned int      version;
	unsigned int      groupCount; // 0..CUSTOM_SPRING_MAX_GROUPS
	CustomSpringGroup groups[CUSTOM_SPRING_MAX_GROUPS];
};

// Gameplay stat overrides read from character.ini. Each bit in `mask` indicates that the corresponding field
// was explicitly set and should override the value loaded from the character's .bin PlayerStats block.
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
	uint32_t mask;
	int      maxStamina;
	int      maxCans;
	int      cansToBoost;
	float    sprayDelay;
	float    gStamina;
	float    jumpDistance;
	unsigned jumpFrames;
	float    airAccel;
	float    airBrake;
	float    airTrickSpeed;
	float    maxSkateSpeed;
	float    flatSkateSpeed;
	float    boostSpeed;
	float    skateAccel;
	int      cornering;
	float    turnBase;
	float    grindMultiplier;
	float    uphillSpeedLoss;
	float    turnSpread;
	float    railSearchRadius;
};

#ifdef __cplusplus
extern "C" {
#endif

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
int          HostCustomCharGetStatOverrides(int charId, struct CustomCharStatOverrides * out);

float        HostCustomCharScale(int charId);
float        HostCustomCharYOffset(int charId);
unsigned int HostCustomCharTrailColor(int charId);
const struct CustomSpringFile * HostCustomCharSprings(int charId);
int          HostCustomCharOutfitCount(int charId);
int          HostCustomCharGetOutfit(int charId);
const char * HostCustomCharOutfitName(int charId);
int          HostCustomCharCycleOutfit(int charId, int delta);
int          HostCustomCharResolveName(const char * name);

#ifdef __cplusplus
}
#endif
