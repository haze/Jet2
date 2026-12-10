/* JSRF Decompilation: JSRF/Files/IconAndSprNormLoaders.cpp
Object 0x00033B40-0x000352CF: the character icon files of FileManager
(eFILETYPE 13: the icon of one character, 16: the icons of the current players;
D:\Media\Disp\charicon\charNN.dat) and the SprNorm sprite files (eFILETYPE 10).

*/

#include <string.h>
#include "IconAndSprNormLoaders.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Core/CustomCharacters.hpp"
#include "Language.hpp"

// The members of FileManager used here, by offset (its declaration holds them unnamed)

extern UINT charIdToIcon_MAYBE[24];             // the icon file of each player
extern ePLAYERCHARID someCharIdMapping[24];      // the player of each character id

static UINT DisplayIdToIconId(UINT id) {
	if (id < 24) return charIdToIcon_MAYBE[id];
	int customIcon = HostCustomCharIconId((int)id);
	if (customIcon >= 0) return (UINT)customIcon;
	int baseDisplay = HostCustomCharBaseDisplayId((int)id);
	return charIdToIcon_MAYBE[(baseDisplay >= 0 && baseDisplay < 24) ? baseDisplay : 0];
}

static UINT CharIdToIconId(UINT charId) {
	if (charId < 24) return charIdToIcon_MAYBE[someCharIdMapping[charId]];
	return DisplayIdToIconId(charId);
}

static void FormatCharIconPath(UINT iconId, char * path, int size) {
	if (HostCustomCharIconDatPath((int)iconId, path, size)) return;
	wsprintf(path, "D:\\Media\\Disp\\charicon\\char%02d.dat", iconId);
}

// Address: 0x00033B40
// Status: matching
// Init of the character icon of one character: queues the read of the icon with this id.
BOOL FileManager::initCharIcon(UINT id) {
	this->iconReadState = 10;
	this->iconReadPending = TRUE;
	this->iconId = id;
	return TRUE;
}

// Address: 0x00033B70
// Status: matching
// Check of the character icon files: whether the icon with this id is loaded.
BOOL FileManager::checkCharIcon(UINT id) {
	CharIconRecord * icon = this->icons;
	while (icon != NULL) {
		if (icon->id == id) {
			return TRUE;
		}
		icon = icon->next;
	}
	return FALSE;
}

// Address: 0x00033BA0
// Status: matching
// Getter of the character icon of one character: the model z (0 to 2) of the icon.
void * FileManager::getCharIcon(UINT id, UINT y, UINT z) {
	CharIconRecord * icon = this->icons;
	while (icon != NULL) {
		if (icon->id == id && z < 3) {
			return icon->models[z];
		}
		icon = icon->next;
	}
	return NULL;
}

// Address: 0x00033BD0
// Status: matching
// Init of the character icons of the current players: starts with the first player.
BOOL FileManager::initCurrentCharIcon_MAYBE(UINT id) {
	this->iconReadState = 10;
	this->iconReadPending = TRUE;
	this->iconId = 0;
	return TRUE;
}

// Address: 0x00033C00
// Status: matching
// Check of the character icons of the current players: whether the read is over.
BOOL FileManager::checkCurrentCharIcon_MAYBE(UINT id) {
	return this->iconReadPending == 0;
}

// Address: 0x00033C10
// Status: matching
// Getter of the character icons of the current players: the model z (0 to 2) of the icon
// of the character with this id.
void * FileManager::getCurrentCharIcon_MAYBE(UINT id, UINT y, UINT z) {
	UINT icon_id = DisplayIdToIconId(id);
	CharIconRecord * icon = this->icons;
	while (icon != NULL) {
		if (icon->id == icon_id && z < 3) {
			return icon->models[z];
		}
		icon = icon->next;
	}
	return NULL;
}

// Address: 0x00033C50
// Status: matching
// Reader of the character icon of one character (D:\Media\Disp\charicon\charNN.dat):
// a tree of sections, read in steps. The first section holds the two textures, the second
// three data tables (copied), the third three models (built over the data of the
// second, sharing no texture here). Every section is relocated (RelocateSection) when it
// is entered, the entry of the next one is kept at 0x1678.
// The states 1 and 2, 4 and 5, 7 and 8 fall through: the entry of the section is set in
// the first one of the pair (so a read that entered the second one directly would use
// an unset entry, which cannot happen).
// The data copies take four times the size of the entry (the original allocates
// size * 4 and copies size bytes).
// A section head takes the next entry through `entry` and the first entry through `section`: VC7 orders
// `pendingIcon + offset` by a hash of each operand's symbol number, and that number depends on how the
// heads are written. Other spellings swap the operands of the loops below.
BOOL FileManager::readCharIcon() {
	char path[256];
	FileSection * section;
	FileSectionEntry * entry;
	switch (this->iconReadState) {
	case 0:
		this->iconReadState = 1;
	case 1:
		entry = this->iconNextSection;
		this->iconSection = (FileSection *)entry->offset;
		this->iconNextSection = (FileSectionEntry *)entry->next;
		RelocateSection(this->iconSection);
		section = this->iconSection;
		entry = &section->first;
		this->iconReadState = 2;
	case 2:
		for (UINT j = 0; j < 2; j++) {
			if (entry->size != 0) {
				this->pendingIcon->textureKeys[j] = g_textureSlots.ParseTexture((void *)entry->offset);
			} else {
				this->pendingIcon->textureKeys[j] = 0;
			}
			entry = (FileSectionEntry *)entry->next;
		}
		this->iconReadState = 3;
		break;
	case 3:
		this->iconReadState = 4;
	case 4:
		entry = this->iconNextSection;
		this->iconSection = (FileSection *)entry->offset;
		this->iconNextSection = (FileSectionEntry *)entry->next;
		RelocateSection(this->iconSection);
		section = this->iconSection;
		entry = &section->first;
		this->iconReadState = 5;
	case 5:
		for (UINT j = 0; j < 3; j++) {
			if (entry->size != 0) {
				this->pendingIcon->data[j] = operator new(entry->size * 4);
				memcpy(this->pendingIcon->data[j], (void *)entry->offset, entry->size);
			} else {
				this->pendingIcon->data[j] = NULL;
			}
			entry = (FileSectionEntry *)entry->next;
		}
		this->iconReadState = 6;
		break;
	case 6:
		this->iconReadState = 7;
	case 7:
		entry = this->iconNextSection;
		this->iconSection = (FileSection *)entry->offset;
		this->iconNextSection = (FileSectionEntry *)entry->next;
		RelocateSection(this->iconSection);
		section = this->iconSection;
		entry = &section->first;
		this->iconReadState = 8;
	case 8:
		for (UINT j = 0; j < 3; j++) {
			if (entry->size != 0) {
				void * node = (void *)(entry->offset + 0x10);
				RelocateModels((void *)entry->offset, node);
				this->pendingIcon->models[j] = new Progress;
				this->pendingIcon->models[j]->Create(g_pMGameGLInterface, g_drawFactory, (ProgressNode *)node);
				this->pendingIcon->models[j]->partTextures = (UINT *)this->pendingIcon->data[j];
				this->pendingIcon->models[j]->flags &= ~1;
			} else {
				this->pendingIcon->models[j] = NULL;
			}
			entry = (FileSectionEntry *)entry->next;
		}
		this->iconReadState = 9;
		break;
	case 9:
		this->pendingIcon->ptrToNextOfPrev = this->ptrToNextOfLastIcon;
		*this->ptrToNextOfLastIcon = this->pendingIcon;
		this->ptrToNextOfLastIcon = &this->pendingIcon->next;
		this->pendingIcon = NULL;
		VirtualFree(this->iconFileBuf, 0, MEM_RELEASE);
		this->iconFileBuf = NULL;
		this->iconReadState = 0xC;
		break;
	case 10: {
		CharIconRecord * icon = this->icons;
		while (icon != NULL) {
			if (icon->id == this->iconId) {
				this->iconReadState = 0xC;
				return FALSE;
			}
			icon = icon->next;
		}
		this->pendingIcon = (CharIconRecord *)operator new(sizeof(CharIconRecord));
		memset(this->pendingIcon, 0, sizeof(CharIconRecord));
		this->pendingIcon->id = this->iconId;
		this->pendingIcon->current = FALSE;
		FormatCharIconPath(this->pendingIcon->id, path, sizeof(path));
		if (this->BeginReadFromPath(path, &this->iconFileBuf)) {
			this->iconReadState = 0xB;
		}
		break;
	}
	case 0xB:
		if (this->CacheHeldFile()) {
			RelocateSection((FileSection *)this->iconFileBuf);
			this->iconNextSection = &((FileSection *)this->iconFileBuf)->first;
			this->iconReadState = 0;
		}
		break;
	case 0xC:
		this->iconReadPending = FALSE;
		return TRUE;
	}
	return FALSE;
}

// Address: 0x00034070
// Status: matching
// Free function of the character icon of one character: drops the read in progress
// (the icon being built and its file), then the icon with this id unless it is held for
// the current players. An icon is released as its models, data copies and textures.
// The search is a for loop with a break and a separate null test: it makes VC7 keep a zero
// in edi for the whole function (a while loop returning from inside used immediates and
// other registers).
void FileManager::freeCharIcon(UINT id) {
	ReleaseSpeakerWindow(id);
	if (this->pendingIcon != NULL) {
		for (UINT j = 0; j < 3; j++) {
			if (this->pendingIcon->models[j] != NULL) {
				delete this->pendingIcon->models[j];
			}
		}
		for (UINT j = 0; j < 3; j++) {
			if (this->pendingIcon->data[j] != NULL) {
				operator delete(this->pendingIcon->data[j]);
			}
		}
		for (UINT j = 0; j < 2; j++) {
			g_textureSlots.ReleaseTexture(this->pendingIcon->textureKeys[j]);
		}
		operator delete(this->pendingIcon);
		this->pendingIcon = NULL;
		if (this->iconFileBuf != NULL) {
			VirtualFree(this->iconFileBuf, 0, MEM_RELEASE);
			this->iconFileBuf = NULL;
		}
	}
	CharIconRecord * icon;
	for (icon = this->icons; icon != NULL; icon = icon->next) {
		if (icon->id == id) break;
	}
	if (icon != NULL) {
		if (icon->current == 0) {
			for (UINT j = 0; j < 3; j++) {
				if (icon->models[j] != NULL) {
					delete icon->models[j];
				}
			}
			for (UINT j = 0; j < 3; j++) {
				if (icon->data[j] != NULL) {
					operator delete(icon->data[j]);
				}
			}
			for (UINT j = 0; j < 2; j++) {
				g_textureSlots.ReleaseTexture(icon->textureKeys[j]);
			}
			*icon->ptrToNextOfPrev = icon->next;
			if (icon->next != NULL) {
				icon->next->ptrToNextOfPrev = icon->ptrToNextOfPrev;
			} else {
				this->ptrToNextOfLastIcon = icon->ptrToNextOfPrev;
			}
			operator delete(icon);
		}
	}
}

// Address: 0x00034200
// Status: matching
// Reader of the character icons of the current players (the same icon loader as 0x33C50
// in the states 0 to 9, see there for the states that fall through): the state 10 takes
// the players one after another (iconId is the player index, up to 0x20 as in the original)
// and starts the read of the icon of the first one whose icon is not loaded yet; the state
// is 0xC (read the file) when one is started, and 0xD (done) when no player is left. The
// original sets state 0xC after a start that was refused too (BeginReadFromPath
// returned 0), which then reads nothing.
BOOL FileManager::readCurrentCharIcon_MAYBE() {
	char path[256];
	FileSection * section;
	FileSectionEntry * entry;
	switch (this->iconReadState) {
	case 0:
		this->iconReadState = 1;
	case 1:
		entry = this->iconNextSection;
		this->iconSection = (FileSection *)entry->offset;
		this->iconNextSection = (FileSectionEntry *)entry->next;
		RelocateSection(this->iconSection);
		section = this->iconSection;
		entry = &section->first;
		this->iconReadState = 2;
	case 2:
		for (UINT j = 0; j < 2; j++) {
			if (entry->size != 0) {
				this->pendingIcon->textureKeys[j] = g_textureSlots.ParseTexture((void *)entry->offset);
			} else {
				this->pendingIcon->textureKeys[j] = 0;
			}
			entry = (FileSectionEntry *)entry->next;
		}
		this->iconReadState = 3;
		break;
	case 3:
		this->iconReadState = 4;
	case 4:
		entry = this->iconNextSection;
		this->iconSection = (FileSection *)entry->offset;
		this->iconNextSection = (FileSectionEntry *)entry->next;
		RelocateSection(this->iconSection);
		section = this->iconSection;
		entry = &section->first;
		this->iconReadState = 5;
	case 5:
		for (UINT j = 0; j < 3; j++) {
			if (entry->size != 0) {
				this->pendingIcon->data[j] = operator new(entry->size * 4);
				memcpy(this->pendingIcon->data[j], (void *)entry->offset, entry->size);
			} else {
				this->pendingIcon->data[j] = NULL;
			}
			entry = (FileSectionEntry *)entry->next;
		}
		this->iconReadState = 6;
		break;
	case 6:
		this->iconReadState = 7;
	case 7:
		entry = this->iconNextSection;
		this->iconSection = (FileSection *)entry->offset;
		this->iconNextSection = (FileSectionEntry *)entry->next;
		RelocateSection(this->iconSection);
		section = this->iconSection;
		entry = &section->first;
		this->iconReadState = 8;
	case 8:
		for (UINT j = 0; j < 3; j++) {
			if (entry->size != 0) {
				void * node = (void *)(entry->offset + 0x10);
				RelocateModels((void *)entry->offset, node);
				this->pendingIcon->models[j] = new Progress;
				this->pendingIcon->models[j]->Create(g_pMGameGLInterface, g_drawFactory, (ProgressNode *)node);
				this->pendingIcon->models[j]->partTextures = (UINT *)this->pendingIcon->data[j];
				this->pendingIcon->models[j]->flags &= ~1;
			} else {
				this->pendingIcon->models[j] = NULL;
			}
			entry = (FileSectionEntry *)entry->next;
		}
		this->iconReadState = 9;
		break;
	case 9:
		this->pendingIcon->ptrToNextOfPrev = this->ptrToNextOfLastIcon;
		*this->ptrToNextOfLastIcon = this->pendingIcon;
		this->ptrToNextOfLastIcon = &this->pendingIcon->next;
		this->pendingIcon = NULL;
		VirtualFree(this->iconFileBuf, 0, MEM_RELEASE);
		this->iconFileBuf = NULL;
		this->iconReadState = 10;
		break;
	case 0xC:
		if (this->CacheHeldFile()) {
			RelocateSection((FileSection *)this->iconFileBuf);
			this->iconNextSection = &((FileSection *)this->iconFileBuf)->first;
			this->iconReadState = 0;
		}
		break;
	case 10:
		while (this->iconId < 0x20) {
			UINT charId = g_lpActMan->GetGlobal((eGLOBAL)(eGLOBAL_CHARID_P1 + this->iconId));
			if (charId != 0xFFFFFFFF) {
				UINT icon = CharIdToIconId(charId);
				if (!this->checkCharIcon(icon)) {
					this->pendingIcon = (CharIconRecord *)operator new(sizeof(CharIconRecord));
					memset(this->pendingIcon, 0, sizeof(CharIconRecord));
					this->pendingIcon->id = icon;
					this->pendingIcon->current = TRUE;
					FormatCharIconPath(this->pendingIcon->id, path, sizeof(path));
					if (this->BeginReadFromPath(path, &this->iconFileBuf)) {
						this->iconReadState = 0xC;
					}
					break;
				}
			}
			this->iconId++;
		}
		if (this->iconId < 0x20) {
			this->iconReadState = 0xC;
			break;
		}
		this->iconReadState = 0xD;
	case 0xD:
		this->iconReadPending = FALSE;
		return TRUE;
	}
	return FALSE;
}

// Address: 0x00034680
// Status: matching
// Free function of the character icons of the current players: drops the read in progress
// as 0x34070 does, then every icon held for the current players.
void FileManager::freeCurrentCharIcon_MAYBE(UINT id) {
	ReleaseSpeakerWindow(DisplayIdToIconId(id));
	if (this->pendingIcon != NULL) {
		for (UINT j = 0; j < 3; j++) {
			if (this->pendingIcon->models[j] != NULL) {
				delete this->pendingIcon->models[j];
			}
		}
		for (UINT j = 0; j < 3; j++) {
			if (this->pendingIcon->data[j] != NULL) {
				operator delete(this->pendingIcon->data[j]);
			}
		}
		for (UINT j = 0; j < 2; j++) {
			g_textureSlots.ReleaseTexture(this->pendingIcon->textureKeys[j]);
		}
		operator delete(this->pendingIcon);
		this->pendingIcon = NULL;
		if (this->iconFileBuf != NULL) {
			VirtualFree(this->iconFileBuf, 0, MEM_RELEASE);
			this->iconFileBuf = NULL;
		}
	}
	CharIconRecord * icon = this->icons;
	while (icon != NULL) {
		CharIconRecord * next = icon->next;
		if (icon->current) {
			for (UINT j = 0; j < 3; j++) {
				if (icon->models[j] != NULL) {
					delete icon->models[j];
				}
			}
			for (UINT j = 0; j < 3; j++) {
				if (icon->data[j] != NULL) {
					operator delete(icon->data[j]);
				}
			}
			for (UINT j = 0; j < 2; j++) {
				g_textureSlots.ReleaseTexture(icon->textureKeys[j]);
			}
			*icon->ptrToNextOfPrev = icon->next;
			if (icon->next != NULL) {
				icon->next->ptrToNextOfPrev = icon->ptrToNextOfPrev;
			} else {
				this->ptrToNextOfLastIcon = icon->ptrToNextOfPrev;
			}
			operator delete(icon);
		}
		icon = next;
	}
}

// Address: 0x00034810
// Status: matching
// Init of the SprNorm files: starts the read.
BOOL FileManager::initSprNorm(UINT id) {
	this->sprNormReadState = 0;
	this->sprNormReadPending = TRUE;
	return TRUE;
}

// Address: 0x00034830
// Status: matching
// Check of the SprNorm files: whether they are loaded.
// The original tests and branches (test; je; mov eax, 1; ret; xor eax, eax; ret) where every
// single test compiles to setne. The inner test on id with two identical returns gives it
// (the shape found for 0x2BFF0): VC7 decides setne before it merges identical tails, so the
// inner test keeps the two returns and then disappears; `id == 0` stands in for the test.
BOOL FileManager::checkSprNorm(UINT id) {
	if (this->sprNormLoaded != NULL) {
		if (id == 0) {
			return TRUE;
		}
		return TRUE;
	}
	return FALSE;
}

// Address: 0x00034850
// Status: matching
// Getter of the SprNorm files: y selects the table, z the entry: the texture handles
// (0), the models (1) or the sprite tables (2).
void * FileManager::getSprNorm(UINT id, UINT y, UINT z) {
	SprNormFiles * files = this->sprNormLoaded;
	if (files != NULL) {
		switch (y) {
		case 0:
			return (void *)files->textures[z];
		case 1:
			return files->models[z];
		case 2:
			return files->sprites[z];
		}
	}
	return NULL;
}

// Address: 0x000348A0
// Status: matching
// Quality: stand-in (a dead test of the state with a goto into its block)
// The test in state 0x14 is dead, and keeps the zero of the store from being hoisted to the switch head.
// Reader of the SprNorm files (D:\Media\Disp\SprNorm<language>.bin and .dat, or the plain
// SprNorm.bin and .dat for the other languages): the .bin holds the sprite data, one entry
// per sprite, and the sprite tables; the .dat the textures and the models. A tree of
// sections, read in steps like the character icons (the states 4 and 5, 7 and 8, 0xD and
// 0xE, 0x10 and 0x11 fall through: the section of the pair is set in the first one).
// The models of the second section of the .dat are built over the data of the .bin, with a
// flag and a texture chosen by the index of the model: the first list of indexes (section
// of the heart-shaped and the other sprites that wait for the model interface) gets the flag 0x40,
// a second list the flag 2 and the draw kind 3, and the third gives the texture 1 and the
// kind 2 (or the kind 5). The indexes are the sprite numbers of the game.
// The section/entry assignments of the states 5, 8 and 0xE are written entry first (the
// order decides which register each reload of the uninitialized pair takes in the next
// state), and the model section of state 0x12 goes through a one-use local.
BOOL FileManager::readSprNorm() {
	char binPath[256];
	char datPath[256];
	FileSection * section;
	FileSectionEntry * entry;
	switch (this->sprNormReadState) {
	case 0:
		if (this->sprNormLoaded != NULL) {
			this->sprNormReadState = 0x14;
		} else {
			this->sprNormPending = (SprNormFiles *)operator new(sizeof(SprNormFiles));
			memset(this->sprNormPending, 0, sizeof(SprNormFiles));
			this->sprNormReadState = 1;
		}
		break;
	case 1:
		switch (g_Language.Get()) {
		case eLANGUAGE_EN:
			strcpy(binPath, "D:\\Media\\Disp\\SprNorm1.bin");
			break;
		case eLANGUAGE_FR:
			strcpy(binPath, "D:\\Media\\Disp\\SprNorm2.bin");
			break;
		case eLANGUAGE_DE:
			strcpy(binPath, "D:\\Media\\Disp\\SprNorm3.bin");
			break;
		case eLANGUAGE_ES:
			strcpy(binPath, "D:\\Media\\Disp\\SprNorm4.bin");
			break;
		default:
			strcpy(binPath, "D:\\Media\\Disp\\SprNorm.bin");
		}
		if (this->BeginReadFromPath(binPath, &this->sprNormFileBuf)) {
			this->sprNormReadState = 2;
		}
		break;
	case 2:
		if (this->CacheHeldFile()) {
			RelocateSection((FileSection *)this->sprNormFileBuf);
			this->sprNormNextSection = &((FileSection *)this->sprNormFileBuf)->first;
			this->sprNormReadState = 4;
		}
		break;
	case 4:
		this->sprNormReadState = 5;
	case 5:
		this->sprNormSection = (FileSection *)this->sprNormNextSection->offset;
		this->sprNormNextSection = (FileSectionEntry *)this->sprNormNextSection->next;
		RelocateSection(this->sprNormSection);
		entry = &this->sprNormSection->first;
		section = this->sprNormSection;
		this->sprNormPending->data = (void **)operator new(section->count << 2);
		this->sprNormReadState = 6;
	case 6:
		for (UINT j = 0; j < section->count; j++) {
			if (entry->size != 0) {
				this->sprNormPending->data[j] = (void *)entry->offset;
			} else {
				this->sprNormPending->data[j] = NULL;
			}
			this->sprNormPending->dataCount++;
			entry = (FileSectionEntry *)entry->next;
		}
		this->sprNormReadState = 7;
		break;
	case 7:
		this->sprNormReadState = 8;
	case 8:
		this->sprNormSection = (FileSection *)this->sprNormNextSection->offset;
		this->sprNormNextSection = (FileSectionEntry *)this->sprNormNextSection->next;
		RelocateSection(this->sprNormSection);
		entry = &this->sprNormSection->first;
		section = this->sprNormSection;
		this->sprNormPending->sprites = (void **)operator new(section->count << 2);
		this->sprNormReadState = 9;
	case 9:
		for (UINT j = 0; j < section->count; j++) {
			if (entry->size != 0) {
				this->sprNormPending->sprites[j] = (void *)entry->offset;
				RelocateEntries(this->sprNormPending->sprites[j]);
			} else {
				this->sprNormPending->sprites[j] = NULL;
			}
			this->sprNormPending->spriteCount++;
			entry = (FileSectionEntry *)entry->next;
		}
		this->sprNormReadState = 3;
		break;
	case 3:
		this->sprNormPending->common = this->sprNormFileBuf;
		this->sprNormFileBuf = NULL;
		this->sprNormReadState = 10;
	case 10:
		switch (g_Language.Get()) {
		case eLANGUAGE_EN:
			strcpy(datPath, "D:\\Media\\Disp\\SprNorm1.dat");
			break;
		case eLANGUAGE_FR:
			strcpy(datPath, "D:\\Media\\Disp\\SprNorm2.dat");
			break;
		case eLANGUAGE_DE:
			strcpy(datPath, "D:\\Media\\Disp\\SprNorm3.dat");
			break;
		case eLANGUAGE_ES:
			strcpy(datPath, "D:\\Media\\Disp\\SprNorm4.dat");
			break;
		default:
			strcpy(datPath, "D:\\Media\\Disp\\SprNorm.dat");
		}
		if (this->BeginReadFromPath(datPath, &this->sprNormFileBuf)) {
			this->sprNormReadState = 0xB;
		}
		break;
	case 0xB:
		if (this->CacheHeldFile()) {
			RelocateSection((FileSection *)this->sprNormFileBuf);
			this->sprNormNextSection = &((FileSection *)this->sprNormFileBuf)->first;
			this->sprNormReadState = 0xD;
		}
		break;
	case 0xD:
		this->sprNormReadState = 0xE;
	case 0xE:
		this->sprNormSection = (FileSection *)this->sprNormNextSection->offset;
		this->sprNormNextSection = (FileSectionEntry *)this->sprNormNextSection->next;
		RelocateSection(this->sprNormSection);
		entry = &this->sprNormSection->first;
		section = this->sprNormSection;
		this->sprNormPending->textures = (DWORD *)operator new(section->count << 2);
		this->sprNormReadState = 0xF;
	case 0xF:
		for (UINT j = 0; j < section->count; j++) {
			if (entry->size != 0) {
				this->sprNormPending->textures[j] = g_textureSlots.ParseTexture((void *)entry->offset);
			}
			this->sprNormPending->textureCount++;
			entry = (FileSectionEntry *)entry->next;
		}
		this->sprNormReadState = 0x10;
		break;
	case 0x10:
		this->sprNormReadState = 0x11;
	case 0x11:
		this->sprNormSection = (FileSection *)this->sprNormNextSection->offset;
		this->sprNormNextSection = (FileSectionEntry *)this->sprNormNextSection->next;
		RelocateSection(this->sprNormSection);
		section = this->sprNormSection;
		entry = &section->first;
		this->sprNormPending->models = (Progress **)operator new(section->count << 2);
		this->sprNormReadState = 0x12;
	case 0x12: {
		UINT total = 0;
		FileSectionEntry * sized = entry;
		for (UINT n = section->count; n > 0; n--) {
			if (sized->size != 0) {
				FileSection * model = (FileSection *)sized->offset;
				total += model->count;
			}
			sized = (FileSectionEntry *)sized->next;
		}
		g_drawFactory->CreateEntryList(total, 0, (CBufferEntryList **)&this->sprNormPending->device);
		for (UINT i = 0; i < section->count; i++) {
			if (entry->size != 0) {
				void * nodes = (void *)(entry->offset + 0x10);
				RelocateModels((void *)entry->offset, nodes);
				this->sprNormPending->models[i] = new Progress;
				switch (i) {
				case 5: case 6: case 7: case 8: case 9: case 0xB:
				case 0x1C: case 0x1D: case 0x1E: case 0x1F: case 0x20: case 0x21: case 0x22: case 0x23:
				case 0x24: case 0x25: case 0x26: case 0x27: case 0x28: case 0x29: case 0x2A: case 0x2B:
				case 0x2C: case 0x2D: case 0x2E: case 0x2F: case 0x30: case 0x31: case 0x32: case 0x33:
				case 0x34: case 0x35: case 0x36: case 0x37: case 0x38:
				case 0x3A: case 0x3B: case 0x3C: case 0x3D: case 0x3E: case 0x3F: case 0x40: case 0x41:
				case 0x42: case 0x43: case 0x44: case 0x45: case 0x46: case 0x47: case 0x48: case 0x49:
				case 0x4B: case 0x4C: case 0x4D: case 0x4E: case 0x4F: case 0x50: case 0x51: case 0x52:
				case 0x53: case 0x54: case 0x55: case 0x56: case 0x57: case 0x58: case 0x59: case 0x5A:
				case 0x5B: case 0x5C: case 0x5D: case 0x5E: case 0x5F: case 0x60: case 0x61: case 0x62:
				case 0x63: case 0x64: case 0x65: case 0x66: case 0x67: case 0x68:
				case 0x6C: case 0x6D: case 0x6E: case 0x6F: case 0x70: case 0x71: case 0x72: case 0x73:
				case 0x74: case 0x75: case 0x76: case 0x77: case 0x78: case 0x79: case 0x7A:
				case 0x7C: case 0x7D: case 0x7E: case 0x7F: case 0x80:
				case 0x94: case 0x95: case 0x97: case 0x98: case 0x99: case 0x9A: case 0x9B:
				case 0x9E:
				case 0xA1: case 0xA2: case 0xA3: case 0xA4: case 0xA5: case 0xA6:
				case 0xF4: case 0xF5: case 0xF6: case 0xF7: case 0xF8: case 0xF9:
				case 0xFB: case 0xFC: case 0xFD: case 0x103:
					this->sprNormPending->models[i]->flags &= ~0x40;
					this->sprNormPending->models[i]->flags |= 0x40;
				}
				switch (i) {
				case 0x3A: case 0x90: case 0x96: case 0xFB: case 0xFC: case 0xFD: case 0x103:
					this->sprNormPending->models[i]->flags &= ~2;
					this->sprNormPending->models[i]->flags |= 2;
					this->sprNormPending->models[i]->shaderIndex = 3;
				}
				this->sprNormPending->models[i]->CreateShared(g_pMGameGLInterface, (CBufferEntryList *)this->sprNormPending->device, (ProgressNode *)nodes);
				this->sprNormPending->models[i]->partTextures = (UINT *)this->sprNormPending->data[i];
				switch (i) {
				case 0: case 2: case 3: case 4: case 0xEE: case 0xF0:
					this->sprNormPending->models[i]->stage1Key = this->sprNormPending->textures[1];
					this->sprNormPending->models[i]->drawMode = 2;
					break;
				case 0x3A: case 0xFB: case 0xFC: case 0xFD: case 0x103:
					this->sprNormPending->models[i]->drawMode = 5;
				}
				this->sprNormPending->models[i]->flags &= ~8;
				this->sprNormPending->models[i]->flags &= ~1;
			} else {
				this->sprNormPending->models[i] = NULL;
			}
			this->sprNormPending->modelCount++;
			entry = (FileSectionEntry *)entry->next;
		}
		this->sprNormReadState = 0x13;
		break;
	}
	case 0x13:
		this->sprNormLoaded = this->sprNormPending;
		this->sprNormPending = NULL;
		this->sprNormReadState = 0x14;
		virtualFree(this->sprNormFileBuf);
		this->sprNormFileBuf = NULL;
		goto done;
	case 0x14:
		if ((WORD)this->sprNormReadState != 0) {
			this->sprNormReadPending = FALSE;
			return TRUE;
		}
	done:
		this->sprNormReadPending = FALSE;
		return TRUE;
	}
	return FALSE;
}

extern UINT charIdToIcon_MAYBE[24];

extern ePLAYERCHARID someCharIdMapping[24];
