/* JSRF Decompilation: JSRF/Menu/CCharacterSelectOverlay.hpp
Declarations for the object at 0x0011AC40-0x0011BAAB (see CCharacterSelectOverlay.cpp):
CCharacterSelectOverlay (vtable 0x001D7D00, 0x434 bytes), the character choice that
the mission manager shows when a character may be picked (the cursor moves over the 24
cells of the character table, the previous, current and next character are drawn with
their stat bars). The mission manager (MissionOverlay) includes this header.
*/

#ifndef CCHARACTERSELECTOVERLAY_HPP
#define CCHARACTERSELECTOVERLAY_HPP

#include "CCharacterGridTypes.hpp"   // CharacterGridMenu.hpp
#include "CUncoveredPauseMenu.hpp"   // RacePathManager.hpp (RepeatTimer, Progress)
#include "PauseScreen.hpp"   // someCharIdArray, someCharIdMapping
#include "../Hud/CTextBox.hpp"   // drawText, TextStringWidth
#include "../../MUSASHI/MMatrix.hpp"

// One of the 24 cells (0x20 bytes) at +0xE4, copied from the table at 0x00225110
struct CharSelectCell {
	int   id;           // 0x00, index into someCharIdArray and the sprites
	DWORD unused_0x04;
	BOOL  unlocked;     // 0x08
	DWORD unused_0x0C;
	DWORD pad_0x10[4];
};

extern CharSelectCell g_charSelectCells[24];
extern char ** statNames[5];

struct CCharacterSelectOverlay : CActBase {
	UINT                  state;          // 0x44
	DWORD                 timer_MAYBE;
	D3DVECTOR             position;       // 0x4C, g_defaultPosition_MAYBE
	ePLAYERCHARID         character;      // 0x58, someCharIdMapping[global 0xD]
	int                   cursor;         // 0x5C, the cell that is picked
	Progress * portraits[24]; // 0x60, FileGet(eFILETYPE_SPRNORM, 0, 1, 0xD6 + i)
	Progress * stats[7];      // 0xC0, FileGet(eFILETYPE_MAP, 0, 1, 0x18 + i)
	Progress * frame;         // 0xDC, FileGet(eFILETYPE_MAP, 0, 1, 0x17)
	float *               values;         // 0xE0, FileGet(eFILETYPE_MAP, 0, 3, 0): seven per cell
	CharSelectCell    cells[24];      // 0xE4
	RepeatTimer       repeat[10];     // 0x3E4, d-pad 0x1000, 0x2000, 0x8000, 0x4000, then the stick
	CharSelectCell *  allCells;       // cells[24] when no custom characters, else heap array of cellCount
	int               cellCount;      // 24 + HostCustomCharCount()

	CCharacterSelectOverlay(CActBase * lpParent, eACTID ActID, eACTFLAG Flags);
	virtual ~CCharacterSelectOverlay();
	virtual void Exec0Default();
	virtual void DrawListDefault(unsigned);

	// Not overridden: execute and draw as in the Default state. Inline (COMDAT),
	// folded by the linker into 0x000AECC0 and 0x000B3DE0.
	void Exec0CoveredPause()   { Exec0Default(); }
	void Exec0UncoveredPause() { Exec0Default(); }
	void DrawListCoveredPause  (unsigned phase) { DrawListDefault(phase); }
	void DrawListUncoveredPause(unsigned phase) { DrawListDefault(phase); }

	void InitCells();
	void ConfirmCharacter();
	void CancelSelect();
	void MoveCursorPrev();
	void MoveCursorNext();
	void State3();
};

// Sets global 0x1B0 (called by the mission manager child)
void SetCancelAllowed(int allowed);

#endif
