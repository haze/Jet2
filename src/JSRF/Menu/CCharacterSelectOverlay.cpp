/* JSRF Decompilation: JSRF/Menu/CCharacterSelectOverlay.cpp
Object 0x0011AC40-0x0011BAAB: CCharacterSelectOverlay (vtable 0x001D7D00, 16 slots; the exception
handler 0x0018A038 serves its constructor). In address order: the destructor (only the
vtable store and the jump to the base destructor), DrawListDefault (slot 3), five helpers,
SetCancelAllowed, the constructor, the scalar deleting destructor (slot 0), the state 3 handler
0x0011B680 and Exec0Default (slot 1).

Order. The file is written from the top down: constructor, destructor, Exec0Default, the state 3
handler and DrawListDefault, then the helpers. The constructor calls InitCells, Exec0Default the
handler and the handler the cursor helpers, all defined behind them, so those three wait; the
scalar deleting destructor follows the constructor and waits for the destructor. The rest comes
out first, then the constructor, the scalar deleting destructor and the handler, and
Exec0Default a pass later.
*/

#include "CCharacterSelectOverlay.hpp"
#include "../Core/CustomCharacters.hpp"
#include "../Event/CFadeManager.hpp"
#include "../Files/Files.hpp"
#include "../Files/Language.hpp"
#include "../Input/PadHost.hpp"

extern char ** charNames[5];
#if JET2_MOD_CHARACTERS
#include <stdio.h>
void RequestCustomCharOutfitReload(UINT charId);
#endif

static ePLAYERCHARID CellCharId(int cellId) {
	if (cellId < 24) return someCharIdArray[cellId];
	return (ePLAYERCHARID)cellId;
}

static const char * CellCharName(int cellId) {
	if (cellId < 24) return charNames[g_Language.Get()][someCharIdArray[cellId]];
	return HostCustomCharName(cellId);
}

static Progress * CellPortrait(CCharacterSelectOverlay * self, int cellId) {
	if (cellId < 24) return self->portraits[cellId];
	int base = HostCustomCharBaseDisplayId(cellId);
	return self->portraits[(base >= 0 && base < 24) ? base : 0];
}

static float CellStatValue(CCharacterSelectOverlay * self, int cellId, int stat) {
	if (cellId >= 24) {
		float v = 0.0f;
		if (HostCustomCharStatBar(cellId, stat, &v)) return v;
		int base = HostCustomCharBaseDisplayId(cellId);
		return self->values[((base >= 0 && base < 24) ? base : 0) * 7 + stat];
	}
	return self->values[cellId * 7 + stat];
}

static void DrawCellPortrait(Progress * portrait, int cellId) {
	if (cellId >= 24) HostCustomCharBeginPortrait(cellId);
	portrait->Draw(NULL, 0.0f);
	if (cellId >= 24) HostCustomCharEndPortrait();
}

// The graphics interface's vtable is read again at every call.

// Address: 0x0011B450
// Status: matching
CCharacterSelectOverlay::CCharacterSelectOverlay(CActBase * lpParent, eACTID ActID, eACTFLAG Flags) :
	CActBase(lpParent, ActID, Flags) {
	this->state = 0;
	this->timer_MAYBE = 0;
	g_lpActMan->SetGlobal((eGLOBAL)0x1AF, 0);
	this->position.x = g_defaultPosition_MAYBE.x;
	this->position.y = g_defaultPosition_MAYBE.y;
	this->position.z = g_defaultPosition_MAYBE.z;
	this->allCells = this->cells;
	this->cellCount = 24;
	DWORD p1 = g_lpActMan->GetGlobal(eGLOBAL_CHARID_P1);
	this->character = p1 < 24 ? someCharIdMapping[p1] : HostCustomCharExists((int)p1) ? (ePLAYERCHARID)p1 : (ePLAYERCHARID)-1;
	this->InitCells();
	this->cursor = 0;
	for (int i = 0; i < this->cellCount; i++) {
		if (this->allCells[i].id == this->character) {
			if (this->allCells[i].unlocked != 0) {
				this->cursor = i;
				goto found;
			}
			break;
		}
	}
	this->cursor = 0;
	while (this->allCells[this->cursor].unlocked != 1) {
		this->cursor++;
	}
found:
	g_lpActMan->SetGlobal(eGLOBAL_SOMECHARID, this->cursor);
	for (int i = 0; i < 10; i++) {
		this->repeat[i].count = 0;
		this->repeat[i].delay = 15;
	}
	this->repeat[4].count = -1;
	this->repeat[5].count = -1;
	for (int i = 0; i < 24; i++) {
		this->portraits[i] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0xD6 + i);
		if (this->portraits[i] != NULL) {
			this->portraits[i]->flags &= ~1;
			this->portraits[i]->flags |= 1;
		}
	}
	for (int i = 0; i < 7; i++) {
		this->stats[i] = (Progress *)FileGet(eFILETYPE_MAP, 0, 1, 0x18 + i);
		if (this->stats[i] != NULL) {
			this->stats[i]->flags &= ~1;
			this->stats[i]->flags |= 1;
		}
	}
	this->frame = (Progress *)FileGet(eFILETYPE_MAP, 0, 1, 0x17);
	if (this->frame != NULL) {
		this->frame->flags &= ~1;
		this->frame->flags |= 1;
	}
	this->values = (float *)FileGet(eFILETYPE_MAP, 0, 3, 0);
	SetFadeStartColour(0xFF000000);
	SetFadeEndColour(0, 0.083333336f);
}

// Address: 0x0011AC40
// Status: matching
// Only the vtable store and the base destructor.
CCharacterSelectOverlay::~CCharacterSelectOverlay() {
	if (this->allCells != NULL && this->allCells != this->cells) {
		operator delete(this->allCells);
		this->allCells = NULL;
	}
}

// Address: 0x0011B660
// Status: matching
// CCharacterSelectOverlay::`scalar_deleting_destructor', generated with the vtable.

// Address: 0x0011BA00
// Status: matching
void CCharacterSelectOverlay::Exec0Default() {
	switch (this->state) {
	case 0:
		this->state = 2;
	case 1:
		if (getSomeUnknownAllocated_0x6Field()) {
			this->state = 2;
		}
		break;
	case 2:
		this->state = 3;
		break;
	case 3:
		if (g_inputs[g_activeController_MAYBE].connected == 0) {
			showReconnectNMessage(g_activeController_MAYBE);
			this->state = 5;
		} else {
			this->State3();
		}
		break;
	case 5:
		if (IsMessageBoxAbsent()) {
			this->state = 3;
		}
		break;
	case 6:
		if (getSomeUnknownAllocated_0x6Field()) {
			g_lpActMan->SetGlobal((eGLOBAL)0x1AF, 2);
			this->state = 7;
		}
		break;
	case 7:
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		break;
	}
}

// Address: 0x0011B680
// Status: matching
// State 3, waiting for the pad. Confirm (A or start) takes the character under the cursor, B
// or back (with global 0x1B0 set) fades out. The d-pad and the left stick move the cursor with
// an auto-repeat: repeat[n].count counts the frames held and repeat[n].delay the frames to the
// next step, which shrinks from 15 to 10 by one every step.
void CCharacterSelectOverlay::State3() {
	if (g_activeControllerInput_MAYBE.pressedButtonMask & 4) {
		this->ConfirmCharacter();
		return;
	}
	if (g_activeControllerInput_MAYBE.pressedButtonMask & 1) {
		this->ConfirmCharacter();
		return;
	}
	if (g_lpActMan->GetGlobal((eGLOBAL)0x1B0) == 1) {
		if (g_activeControllerInput_MAYBE.pressedButtonMask & 8) {
			this->CancelSelect();
			return;
		}
		if (g_activeControllerInput_MAYBE.pressedButtonMask & 2) {
			this->CancelSelect();
			return;
		}
	}
#if JET2_MOD_CHARACTERS
	{
		int outfitDelta = 0;
		if (g_activeControllerInput_MAYBE.pressedButtonMask & 0x1000) outfitDelta = -1;
		else if (g_activeControllerInput_MAYBE.pressedButtonMask & 0x2000) outfitDelta = 1;
		if (g_activeControllerInput_MAYBE.lStickY <= -0.5f && this->repeat[4].count == -1) outfitDelta = 1;
		if (g_activeControllerInput_MAYBE.lStickY >= 0.5f && this->repeat[5].count == -1) outfitDelta = -1;
		if (outfitDelta != 0 && g_lpActMan->GetGlobal((eGLOBAL)0x1AD) == 0) {
			int cid = this->allCells[this->cursor].id;
			if (cid >= CUSTOM_CHAR_BASE_ID && HostCustomCharOutfitCount(cid) > 1) {
				HostCustomCharCycleOutfit(cid, outfitDelta);
				RequestCustomCharOutfitReload((UINT)cid);
			}
		}
		int bucketDelta = HostCustomCharPollBucketDelta();
		if (bucketDelta == 0) {
			if (g_activeControllerInput_MAYBE.pressedButtonMask & (0x80 | 0x100)) bucketDelta = -1;
			else if (g_activeControllerInput_MAYBE.pressedButtonMask & (0x10 | 0x200)) bucketDelta = 1;
		}
		if (bucketDelta != 0) {
			int cid = this->allCells[this->cursor].id;
			if (cid >= CUSTOM_CHAR_BASE_ID) {
				HostCustomCharCycleBucket(cid, bucketDelta);
			}
		}
	}
#endif
	if (g_activeControllerInput_MAYBE.heldButtonMask & 0x1000) {
		this->repeat[0].count++;
		if (this->repeat[0].count > this->repeat[0].delay) {
			int delay = this->repeat[0].delay - 1;
			this->repeat[0].count = 0;
			this->repeat[0].delay = delay;
			if (delay < 10) {
				this->repeat[0].delay = 10;
			}
		}
	} else {
		this->repeat[0].count = 0;
		this->repeat[0].delay = 15;
	}
	if (g_activeControllerInput_MAYBE.lStickY <= -0.5f) {
		if (this->repeat[4].count == -1) {
			this->repeat[4].count = 0;
		} else {
			this->repeat[4].count++;
			if (this->repeat[4].count > this->repeat[4].delay) {
				int delay = this->repeat[4].delay - 1;
				this->repeat[4].count = 0;
				this->repeat[4].delay = delay;
				if (delay < 10) {
					this->repeat[4].delay = 10;
				}
			}
		}
	} else {
		this->repeat[4].count = -1;
		this->repeat[4].delay = 15;
	}
	if (g_activeControllerInput_MAYBE.heldButtonMask & 0x2000) {
		this->repeat[1].count++;
		if (this->repeat[1].count > this->repeat[1].delay) {
			int delay = this->repeat[1].delay - 1;
			this->repeat[1].count = 0;
			this->repeat[1].delay = delay;
			if (delay < 10) {
				this->repeat[1].delay = 10;
			}
		}
	} else {
		this->repeat[1].count = 0;
		this->repeat[1].delay = 15;
	}
	if (g_activeControllerInput_MAYBE.lStickY >= 0.5f) {
		if (this->repeat[5].count == -1) {
			this->repeat[5].count = 0;
		} else {
			this->repeat[5].count++;
			if (this->repeat[5].count > this->repeat[5].delay) {
				int delay = this->repeat[5].delay - 1;
				this->repeat[5].count = 0;
				this->repeat[5].delay = delay;
				if (delay < 10) {
					this->repeat[5].delay = 10;
				}
			}
		}
	} else {
		this->repeat[5].count = -1;
		this->repeat[5].delay = 15;
	}
	if (g_activeControllerInput_MAYBE.pressedButtonMask & 0x4000) {
		this->MoveCursorPrev();
	}
	if (g_activeControllerInput_MAYBE.heldButtonMask & 0x4000) {
		this->repeat[3].count++;
		if (this->repeat[3].count > this->repeat[3].delay) {
			this->MoveCursorPrev();
			this->repeat[3].count = 0;
			this->repeat[3].delay = this->repeat[3].delay - 1;
			if (this->repeat[3].delay < 10) {
				this->repeat[3].delay = 10;
			}
		}
	} else {
		this->repeat[3].count = 0;
		this->repeat[3].delay = 15;
	}
	if (g_activeControllerInput_MAYBE.lStickX <= -0.5f) {
		if (this->repeat[7].count == -1) {
			this->repeat[7].count = 0;
			this->MoveCursorPrev();
		} else {
			this->repeat[7].count++;
			if (this->repeat[7].count > this->repeat[7].delay) {
				this->MoveCursorPrev();
				this->repeat[7].count = 0;
				this->repeat[7].delay = this->repeat[7].delay - 1;
				if (this->repeat[7].delay < 10) {
					this->repeat[7].delay = 10;
				}
			}
		}
	} else {
		this->repeat[7].count = -1;
		this->repeat[7].delay = 15;
	}
	if (g_activeControllerInput_MAYBE.pressedButtonMask & 0x8000) {
		this->MoveCursorNext();
	}
	if (g_activeControllerInput_MAYBE.heldButtonMask & 0x8000) {
		this->repeat[2].count++;
		if (this->repeat[2].count > this->repeat[2].delay) {
			this->MoveCursorNext();
			this->repeat[2].count = 0;
			this->repeat[2].delay = this->repeat[2].delay - 1;
			if (this->repeat[2].delay < 10) {
				this->repeat[2].delay = 10;
			}
		}
	} else {
		this->repeat[2].count = 0;
		this->repeat[2].delay = 15;
	}
	if (g_activeControllerInput_MAYBE.lStickX >= 0.5f) {
		if (this->repeat[6].count == -1) {
			this->repeat[6].count = 0;
			this->MoveCursorNext();
		} else {
			this->repeat[6].count++;
			if (this->repeat[6].count > this->repeat[6].delay) {
				this->MoveCursorNext();
				this->repeat[6].count = 0;
				this->repeat[6].delay = this->repeat[6].delay - 1;
				if (this->repeat[6].delay < 10) {
					this->repeat[6].delay = 10;
				}
			}
		}
	} else {
		this->repeat[6].count = -1;
		this->repeat[6].delay = 15;
	}
}

// Address: 0x0011AC50
// Status: matching
// Draws the previous, the current and the next unlocked character: a portrait and the name
// each, and for the current one the seven stat bars with their names.
void CCharacterSelectOverlay::DrawListDefault(unsigned phase) {
	switch (phase) {
	case 0:
	case 8:
		break;
	case 7:
		this->m_fZ = 1.0f;
		return;
	default:
		return;
	}
	if (this->state == 3 || (this->state > 4 && this->state <= 6)) {
		g_pMGameGLInterface->SetDepthBias(-25.0f);
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&this->position.x);
		LightSettings light = *g_lightStack.ptrIntoArray1;
		light.lightDirection1.x = 0.0f;
		light.lightDirection1.y = 0.0f;
		light.lightDirection1.z = 1.0f;
		light.fogEnable = FALSE;
		light.lightColour = 0xFFFFFF;
		light.ambient = 0;
		g_lightStack.PushPart();
		g_lightStack.SetPart(&light);
		g_lightStack.ApplyPartLights(FALSE);
		if (this->frame != NULL) {
			this->frame->Draw(NULL, 0.0f);
		}
		int prev = this->cursor - 1;
		if (prev < 0) {
			prev = this->cellCount - 1;
		}
		while (this->allCells[prev].unlocked != 1) {
			prev--;
			if (prev < 0) {
				prev = this->cellCount - 1;
			}
		}
		CharSelectCell * cell = &this->allCells[prev];
		Progress * portrait = CellPortrait(this, cell->id);
		if (portrait != NULL) {
			PushMatrix();
			TranslateTransformed(portrait->meshes->nodeMatrix.m);
			SetTranslateTransformed(13.0f, -39.0f, -2.0f);
			SetTranslateTransformedCoord(portrait->meshes->nodeMatrix.m);
			Scale(0.6f, 0.6f, 1.0f);
			TranslateTransformed(portrait->meshes->nodeMatrix.m);
			portrait->SetPartColour(0xFF323232);
			DrawCellPortrait(portrait, cell->id);
			portrait->SetPartColour(0xFF94FFDB);
			PopMatrix();
		}
		const char * name = CellCharName(cell->id);
		float width = TextStringWidth(0.6f, (char *)name) * 0.5f;
		drawText(130.0f - width, 416.0f, 1.1f, 0xFF000064, 0.6f, 0.6f, (char *)name);
		int curId = this->allCells[this->cursor].id;
		portrait = CellPortrait(this, curId);
		if (portrait != NULL) {
			PushMatrix();
			TranslateTransformed(portrait->meshes->nodeMatrix.m);
			SetTranslateTransformed(32.0f, -39.0f, -2.0f);
			portrait->SetPartColour(0xFF323232);
			DrawCellPortrait(portrait, curId);
			portrait->SetPartColour(0xFF94FFDB);
			PopMatrix();
		}
#if JET2_MOD_CHARACTERS
		if (curId >= CUSTOM_CHAR_BASE_ID) {
			const char * bucket = HostCustomCharBucket(curId);
			if (bucket && bucket[0] != '\0') {
				char bbuf[64];
				int bi = 0;
				while (bucket[bi] != '\0' && bi < 63) {
					char ch = bucket[bi];
					bbuf[bi] = (ch >= 'a' && ch <= 'z') ? (char)(ch - 32) : ch;
					bi++;
				}
				bbuf[bi] = '\0';
				float bw = TextStringWidth(0.53f, bbuf);
				// Right-align above the stat bars where the slanted golden panel opens up.
				drawText(576.0f - bw, 211.0f, 1.1f, 0xFF000064, 0.53f, 0.53f, bbuf);
			}
		}
#endif
		for (int i = 0; i < 7; i++) {
			if (this->stats[i] != NULL) {
				PushMatrix();
				SetTranslateTransformedCoord(this->stats[i]->meshes->nodeMatrix.m);
				ScaleX(CellStatValue(this, curId, i));
				TranslateTransformed(this->stats[i]->meshes->nodeMatrix.m);
				this->stats[i]->Draw(NULL, 0.0f);
				PopMatrix();
			}
			float offset = (float)i * 16.0f;
			drawText(340.0f, offset + 230.0f, 1.1f, 0xFF000064, 0.53f, 0.53f, statNames[g_Language.Get()][i]);
		}
		name = CellCharName(curId);
		width = TextStringWidth(0.8f, (char *)name) * 0.5f;
		drawText(320.0f - width, 416.0f, 1.1f, 0xFF000064, 0.8f, 0.8f, (char *)name);
#if JET2_MOD_CHARACTERS
		if (curId >= CUSTOM_CHAR_BASE_ID && HostCustomCharOutfitCount(curId) > 1) {
			char obuf[96];
			sprintf(obuf, "OUTFIT %d/%d: %s", HostCustomCharGetOutfit(curId) + 1, HostCustomCharOutfitCount(curId), HostCustomCharOutfitName(curId));
			float ow = TextStringWidth(0.5f, obuf) * 0.5f;
			drawText(320.0f - ow, 444.0f, 1.1f, 0xFF000064, 0.5f, 0.5f, obuf);
		}
#endif
		int next = this->cursor + 1;
		if (next >= this->cellCount) {
			next = 0;
		}
		while (this->allCells[next].unlocked != 1) {
			next++;
			if (next >= this->cellCount) {
				next = 0;
			}
		}
		cell = &this->allCells[next];
		portrait = CellPortrait(this, cell->id);
		if (portrait != NULL) {
			PushMatrix();
			TranslateTransformed(portrait->meshes->nodeMatrix.m);
			SetTranslateTransformed(51.0f, -39.0f, -2.0f);
			SetTranslateTransformedCoord(portrait->meshes->nodeMatrix.m);
			Scale(0.6f, 0.6f, 1.0f);
			TranslateTransformed(portrait->meshes->nodeMatrix.m);
			portrait->SetPartColour(0xFF323232);
			DrawCellPortrait(portrait, cell->id);
			portrait->SetPartColour(0xFF94FFDB);
			PopMatrix();
		}
		name = CellCharName(cell->id);
		width = TextStringWidth(0.6f, (char *)name) * 0.5f;
		drawText(510.0f - width, 416.0f, 1.1f, 0xFF000064, 0.6f, 0.6f, (char *)name);
		g_lightStack.PopPart();
		PopMatrix();
		g_pMGameGLInterface->SetDepthBias(0.0f);
	}
}

// Address: 0x0011B240
// Status: matching
// Copies the cell table and marks the cells of the unlocked characters.
void CCharacterSelectOverlay::InitCells() {
	int customCount = HostCustomCharCount();
	this->cellCount = 24 + customCount;
	if (customCount > 0) {
		this->allCells = (CharSelectCell *)operator new(this->cellCount * sizeof(CharSelectCell));
		memset(this->allCells, 0, this->cellCount * sizeof(CharSelectCell));
	} else {
		this->allCells = this->cells;
	}
	memcpy(this->cells, g_charSelectCells, sizeof(this->cells));
	memcpy(this->allCells, g_charSelectCells, sizeof(this->cells));
	for (int i = 0; i < 24; i++) {
		if (g_SaveData.IsCharacterUnlocked(someCharIdArray[this->allCells[i].id])) {
			this->allCells[i].unlocked = 1;
			this->cells[i].unlocked = 1;
		}
	}
	for (int k = 0; k < customCount; k++) {
		this->allCells[24 + k].id = CUSTOM_CHAR_BASE_ID + k;
		this->allCells[24 + k].unlocked = 1;
	}
}

// Address: 0x0011B290
// Status: matching
// Confirm: keeps the character under the cursor in global 0xD and closes (state 7).
void CCharacterSelectOverlay::ConfirmCharacter() {
	if (g_lpActMan->GetGlobal((eGLOBAL)0x1AD) == 0) {
		g_lpActMan->SetGlobal(eGLOBAL_CHARID_P1, CellCharId(this->allCells[this->cursor].id));
		g_lpActMan->SetGlobal((eGLOBAL)0x1AF, 1);
		this->state = 7;
	}
}

// Address: 0x0011B2F0
// Status: matching
// Cancel: fades out (state 6).
void CCharacterSelectOverlay::CancelSelect() {
	if (g_lpActMan->GetGlobal((eGLOBAL)0x1AD) == 0) {
		SetFadeEndColour(0xFF000000, (1.0f / 60.0f));
		this->state = 6;
	}
}

// Address: 0x0011B330
// Status: matching
// Moves the cursor to the previous unlocked cell.
void CCharacterSelectOverlay::MoveCursorPrev() {
	if (g_lpActMan->GetGlobal((eGLOBAL)0x1AD) == 0) {
		this->cursor--;
		if (this->cursor < 0) {
			this->cursor = this->cellCount - 1;
		}
		while (this->allCells[this->cursor].unlocked != 1) {
			this->cursor--;
			if (this->cursor < 0) {
				this->cursor = this->cellCount - 1;
			}
		}
		g_lpActMan->SetGlobal(eGLOBAL_SOMECHARID, this->cursor);
	}
}

// Address: 0x0011B3A0
// Status: matching
// Moves the cursor to the next unlocked cell.
void CCharacterSelectOverlay::MoveCursorNext() {
	if (g_lpActMan->GetGlobal((eGLOBAL)0x1AD) == 0) {
		this->cursor++;
		if (this->cursor >= this->cellCount) {
			this->cursor = 0;
		}
		while (this->allCells[this->cursor].unlocked != 1) {
			this->cursor++;
			if (this->cursor >= this->cellCount) {
				this->cursor = 0;
			}
		}
		g_lpActMan->SetGlobal(eGLOBAL_SOMECHARID, this->cursor);
	}
}

// Address: 0x0011B420
// Status: matching
void SetCancelAllowed(int allowed) {
	if (allowed != 0) {
		g_lpActMan->SetGlobal((eGLOBAL)0x1B0, 1);
		return;
	}
	g_lpActMan->SetGlobal((eGLOBAL)0x1B0, 0);
}

// Address: 0x00225110
CharSelectCell g_charSelectCells[24] = {
	{ 8, 0, 0, 0, { 3, 1, 0x14, 4 } },
	{ 1, 0, 0, 0, { 0, 2, 0x15, 5 } },
	{ 2, 0, 0, 0, { 1, 3, 0x16, 6 } },
	{ 0, 0, 0, 0, { 2, 0, 0x13, 7 } },
	{ 3, 0, 0, 0, { 7, 5, 0, 8 } },
	{ 5, 0, 0, 0, { 4, 6, 1, 9 } },
	{ 9, 0, 0, 0, { 5, 7, 2, 0xa } },
	{ 4, 0, 0, 0, { 6, 4, 3, 0xb } },
	{ 6, 0, 0, 0, { 0xb, 9, 4, 0xc } },
	{ 7, 0, 0, 0, { 8, 0xa, 5, 0xd } },
	{ 0xa, 0, 0, 0, { 9, 0xb, 6, 0xe } },
	{ 0xb, 0, 0, 0, { 0xa, 8, 7, 0xf } },
	{ 0xc, 0, 0, 0, { 0xf, 0xd, 8, 0x10 } },
	{ 0xd, 0, 0, 0, { 0xc, 0xe, 9, 0x11 } },
	{ 0xe, 0, 0, 0, { 0xd, 0xf, 0xa, 0x12 } },
	{ 0xf, 0, 0, 0, { 0xe, 0xc, 0xb, 0x13 } },
	{ 0x10, 0, 0, 0, { 0x13, 0x11, 0xc, 0x14 } },
	{ 0x11, 0, 0, 0, { 0x10, 0x12, 0xd, 0x15 } },
	{ 0x12, 0, 0, 0, { 0x11, 0x13, 0xe, 0x16 } },
	{ 0x14, 0, 0, 0, { 0x12, 0x10, 0xf, 3 } },
	{ 0x15, 0, 0, 0, { 0x16, 0x15, 0x10, 0 } },
	{ 0x13, 0, 0, 0, { 0x14, 0x16, 0x11, 1 } },
	{ 0x16, 0, 0, 0, { 0x15, 0x14, 0x12, 2 } },
	{ 0x17, 0, 0, 0, { 0x16, 0x14, 0x13, 3 } }
};

// Address: 0x00225410
char * g_statNamesJapanese[7] = {
	"\203X\203^\203~\203i",
	"\202f\203X\203^\203~\203i",
	"\203X\203v\203\214\201[",
	"\203O\203\211\203t\203B\203e\203B",
	"\203J\203\\\203N",
	"\203R\201[\203i\201[",
	"\203O\203\211\203C\203\223\203h"
};

// Address: 0x0022542C
char * g_statNamesEnglish[7] = {
	"STAMINA",
	"G-STAMINA",
	"SPRAY",
	"GRAFFITI",
	"ACCELERATION",
	"CORNERING",
	"GRIND"
};

// Address: 0x00225448
char * g_statNamesGerman[7] = {
	"STAMINA",
	"G-STAMINA",
	"SPRAY",
	"GRAFFITI",
	"ACCELERATION",
	"CORNERING",
	"GRIND"
};

// Address: 0x00225464
char * g_statNamesFrench[7] = {
	"STAMINA",
	"G-STAMINA",
	"SPRAY",
	"GRAFFITI",
	"ACCELERATION",
	"CORNERING",
	"GRIND"
};

// Address: 0x00225480
char * g_statNamesSpanish[7] = {
	"STAMINA",
	"G-STAMINA",
	"SPRAY",
	"GRAFFITI",
	"ACCELERATION",
	"CORNERING",
	"GRIND"
};

extern char * g_statNamesJapanese[7];
extern char * g_statNamesEnglish[7];
extern char * g_statNamesGerman[7];
extern char * g_statNamesFrench[7];
extern char * g_statNamesSpanish[7];
// Address: 0x0022549C
char ** statNames[5] = {
	g_statNamesJapanese,
	g_statNamesEnglish,
	g_statNamesFrench,
	g_statNamesGerman,
	g_statNamesSpanish
};
