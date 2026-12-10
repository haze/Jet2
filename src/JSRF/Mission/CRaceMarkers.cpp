/* JSRF Decompilation: JSRF/Mission/CRaceMarkers.cpp
Object 0x0010ABD0-0x0010B73F: the action CRaceMarkers (vtable 0x001D20E0,
16 slots; the exception handler 0x00189BE8 serves its constructor).


The markers show how far each player has got in a race: the plate (a sprite of the game
files, tinted by the player's colour), the icon of the character and the progress as the frame
of both animations.
*/

#include <string.h>
#include "CRaceMarkers.hpp"
#include "../Core/CustomCharacters.hpp"
#include "../Files/Files.hpp"

static UINT RaceMarkerIconId(int displayId) {
	if (displayId >= 0 && displayId < 24) return charIdToIcon_MAYBE[displayId];
	int custom = HostCustomCharIconId(displayId);
	if (custom >= 0) return (UINT)custom;
	int base = HostCustomCharBaseDisplayId(displayId);
	return charIdToIcon_MAYBE[(base >= 0 && base < 24) ? base : 0];
}

extern BOOL g_alphaBlendEnabled;

// Address: 0x0010ABD0
// Status: matching
// Sets the slot of each marker by the kind of game (global 0x1BA), then the kind of each marker:
// from the characters of the players (kinds 5 and 6) or from globals 0x1BC-0x1BF.
// Original defect: leaderTeam (+0x124) is not initialized here, although phase 2
// of Exec0Default may read it before a leader change assigns it.
CRaceMarkers::CRaceMarkers(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, eACTID ownerId) :
	CActBase(lpParent, ActID, ActFlag) {
	this->ownerId = ownerId;
	memset(this->markers, 0, sizeof(this->markers));
	this->frameA = NULL;
	this->position[0] = -32.0f;
	this->position[1] = 24.0f;
	this->position[2] = 1220.0f;
	this->versusMode_MAYBE = g_lpActMan->GetGlobal((eGLOBAL)0x1B6);
	this->versusOption_MAYBE = g_lpActMan->GetGlobal((eGLOBAL)0x1B8);
	this->gameKind_MAYBE = g_lpActMan->GetGlobal((eGLOBAL)0x1BA);
	if (this->gameKind_MAYBE >= 5 && this->gameKind_MAYBE <= 6) {
		int present = 0;
		UINT absent = 0;
		for (int i = 0; i < 4; i++) {
			int character = (int)g_lpActMan->GetGlobal((eGLOBAL)(eGLOBAL_CHARID_P1 + i));
			if (character >= 0) {
				switch (present) {
				case 1:
					this->markers[i].kind = 2;
					break;
				case 2:
					this->markers[i].kind = 3;
					break;
				case 3:
					this->markers[i].kind = 4;
					break;
				default:
					this->markers[i].kind = 1;
					break;
				}
				present++;
			} else {
				if (this->gameKind_MAYBE == 5 && absent > 0) {
					this->markers[i].kind = 0;
				} else {
					switch (absent) {
					case 0:
						this->markers[i].kind = 5;
						break;
					case 1:
						this->markers[i].kind = 6;
						break;
					}
				}
				absent++;
			}
		}
	} else {
		for (int i = 0; i < 4; i++) {
			switch (g_lpActMan->GetGlobal((eGLOBAL)(0x1BC + i))) {
			case 3:
				this->markers[i].kind = 3;
				break;
			case 0:
				this->markers[i].kind = 5;
				break;
			case 1:
				this->markers[i].kind = 1;
				break;
			case 2:
				this->markers[i].kind = 2;
				break;
			case 4:
				this->markers[i].kind = 4;
				break;
			case 0xFFFFFFFF:
				this->markers[i].kind = 0;
				break;
			}
		}
	}
	switch (this->gameKind_MAYBE) {
	case 0:
	case 5:
		this->markers[0].slot = 0;
		this->markers[1].slot = 0;
		this->markers[2].slot = 0;
		this->markers[3].slot = 0;
		break;
	case 1:
	case 6:
		this->markers[0].slot = 1;
		this->markers[1].slot = 1;
		this->markers[2].slot = 2;
		this->markers[3].slot = 2;
		break;
	case 2:
		this->markers[0].slot = 1;
		this->markers[1].slot = 2;
		this->markers[2].slot = 1;
		this->markers[3].slot = 2;
		break;
	case 3:
		this->markers[0].slot = 1;
		this->markers[1].slot = 2;
		this->markers[2].slot = 2;
		this->markers[3].slot = 1;
		break;
	}
	this->frameA = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x8F);
	if (this->frameA != NULL) {
		this->frameA->flags &= ~1;
		this->frameA->flags |= 1;
		this->frameA->flags &= ~8;
	}
	this->frameB = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0xEF);
	if (this->frameB != NULL) {
		this->frameB->flags &= ~1;
		this->frameB->flags |= 1;
	}
	this->phase = 0;
	this->leader = -1.0f;
	this->leaderPlayer = -1;
}

// 0x0010AF00 is the destructor (the vtable store and a jump to the base destructor), generated here.

// Address: 0x0010AF00
// Status: matching
CRaceMarkers::~CRaceMarkers() {
}

// Address: 0x0010AF10
// Status: matching
// The four marker compares of the ball's team are a loop (fully unrolled by VC7); written out they
// let the scheduler store the team before the player.
// Phase 0 counts the players that have a character (all the controllers with the same flag of the
// mission, or the cameras allocated) and, once every marker has one, moves the used markers to the
// front and goes to phase 1; phase 1 makes the plates and the icons; phase 2 follows the progress
// of each player along the lap, and the progress of the player of the ball's team.
void CRaceMarkers::Exec0Default() {
	int found = 0;
	int multiple = 0;
	switch (this->phase) {
	case 2: {
		int lapLength = g_RacePathManager.getLapLength_MAYBE();
		for (int i = 0; i < 4; i++) {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(this->markers[i].player + eACTID_SOMEPLAYERSTATE_MIN));
			if (state != NULL) {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
				if (player != NULL && player->racePathMember != NULL) {
					this->markers[i].progress = (float)player->racePathMember->section / lapLength;
				}
			}
		}
		int player;
		int team;
		if (g_CarriedBall.GetCarrier(&player, &team)) {
			if (team != this->leaderTeam) {
				this->leaderPlayer = player;
				this->leaderTeam = team;
				for (int k = 0; k < 4; k++) {
					if ((int)this->markers[k].player == player) {
						this->leader = this->markers[k].progress;
					}
				}
			}
		} else if (g_CarriedBall.GetSecondDWORDMember() == 0) {
			this->leader = -1.0f;
			this->leaderPlayer = -1;
			this->leaderTeam = -1;
		}
		break;
	}
	case 1: {
		this->phase = 2;
		RaceMarker * marker = this->markers;
		for (int n = 4; n != 0; n--, marker++) {
			switch (marker->kind) {
			case 1:
				marker->sprite = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x88);
				marker->colour = 0xFFFA9C37;
				break;
			case 2:
				marker->sprite = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x89);
				marker->colour = 0xFFB4D400;
				break;
			case 3:
				marker->sprite = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x8A);
				marker->colour = 0xFF007DB8;
				break;
			case 4:
				marker->sprite = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x8B);
				marker->colour = 0xFF00AB4A;
				break;
			case 5:
				marker->sprite = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x8C);
				marker->colour = 0xFFFF6400;
				break;
			case 6:
				marker->sprite = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x8D);
				marker->colour = 0xFF00FFFF;
				break;
			}
			if (marker->sprite != NULL) {
				marker->sprite->flags &= ~1;
				marker->sprite->flags |= 1;
			}
			if (marker->slot == 1) {
				marker->colour = 0xFFDCB400;
			} else if (marker->slot == 2) {
				marker->colour = 0xFF009696;
			}
			marker->icon = (Progress *)FileGet(eFILETYPE_CHARICON, RaceMarkerIconId(marker->character), 0, 0);
			if (marker->icon != NULL) {
				marker->icon->flags &= ~1;
				marker->icon->flags |= 1;
				marker->icon->flags &= ~8;
			}
		}
		break;
	}
	case 0: {
		CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
		if (mission != NULL && (multiple = mission->layout->multipleControllers) != 0) {
			switch (this->gameKind_MAYBE) {
			case 5:
				this->players = 2;
				break;
			case 6:
				this->players = 4;
				break;
			default:
				this->players = g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED);
				break;
			}
		} else {
			this->players = 4;
		}
		for (int i = 0; i < 4; i++) {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(i + eACTID_SOMEPLAYERSTATE_MIN));
			if (state != NULL) {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
				if (player != NULL) {
					this->markers[i].character = player->charID < 24 ? someCharIdMapping[player->charID] : (ePLAYERCHARID)player->charID;
					this->markers[i].player = player->controllerIndex;
					found++;
				}
			}
		}
		if (found == this->players && found != 0 && this->players != 0) {
			this->phase = 1;
			if (multiple == 0 || this->players <= 2 || (this->gameKind_MAYBE >= 5 && this->gameKind_MAYBE <= 6)) {
				this->layout = 0;
			} else {
				this->layout = 1;
			}
			this->yOffset = 0.0f;
			if (this->layout == 0) {
				this->yOffset = -18.7013f;
				this->markers[0].animation = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x22);
				this->markers[0].iconAnim = FileGet(eFILETYPE_SPRNORM, 0, 2, 0x1A);
				this->markers[1].animation = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x23);
				this->markers[1].iconAnim = FileGet(eFILETYPE_SPRNORM, 0, 2, 0x1B);
				this->markers[2].animation = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x24);
				this->markers[2].iconAnim = FileGet(eFILETYPE_SPRNORM, 0, 2, 0x1C);
				this->markers[3].animation = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x25);
				this->markers[3].iconAnim = FileGet(eFILETYPE_SPRNORM, 0, 2, 0x1D);
			} else if (this->layout == 1) {
				this->markers[0].animation = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x1E);
				this->markers[0].iconAnim = FileGet(eFILETYPE_SPRNORM, 0, 2, 0x16);
				this->markers[1].animation = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x1F);
				this->markers[1].iconAnim = FileGet(eFILETYPE_SPRNORM, 0, 2, 0x17);
				this->markers[2].animation = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x20);
				this->markers[2].iconAnim = FileGet(eFILETYPE_SPRNORM, 0, 2, 0x18);
				this->markers[3].animation = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x21);
				this->markers[3].iconAnim = FileGet(eFILETYPE_SPRNORM, 0, 2, 0x19);
			}
			for (int i = 0; i < 4; i++) {
				if (this->markers[i].kind != 0) {
					for (int n = 0; n < i; n++) {
						if (this->markers[n].kind == 0) {
							this->markers[n] = this->markers[i];
							memset(&this->markers[i], 0, sizeof(RaceMarker));
							break;
						}
					}
				}
			}
		}
		break;
	}
	}
}

// Address: 0x0010B430
// Status: matching
// Draws the markers in phase 2: the frame, then for each marker the plate tinted with its colour
// and the icon of the character, both at the progress of the player, and last the second frame at
// the progress of the leader.
void CRaceMarkers::DrawListDefault(unsigned phase) {
	if (this->phase == 2) {
	switch (phase) {
	case 0:
	case 3:
	case 5:
	case 8: {
		BOOL blend = g_alphaBlendEnabled;
		if (g_alphaBlendEnabled != TRUE) {
			g_alphaBlendEnabled = TRUE;
			g_pMGameGLInterface->setAlphaBlendEnabled(TRUE);
		}
		g_pMGameGLInterface->SetDepthBias(-24.9f);
		PushIdentityMatrix();
		SetTranslateTransformedCoord(this->position);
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
		if (this->frameA != NULL) {
			PushMatrix();
			TranslateY(this->yOffset);
			this->frameA->Draw(NULL, 0.0f);
			PopMatrix();
		}
		for (int i = 0; i < 4; i++) {
			RaceMarker * marker = &this->markers[i];
			if (marker->sprite != NULL && marker->icon != NULL && marker->kind != 0) {
				DWORD material;
				PushMatrix();
				g_pMGameGLInterface->GetMaterialPart(marker->sprite->meshes->parts->texture, 1, &material);
				g_pMGameGLInterface->SetMaterialPart(marker->sprite->meshes->parts->texture, 1, marker->colour);
				marker->sprite->Draw(marker->animation, marker->progress);
				g_pMGameGLInterface->SetMaterialPart(marker->sprite->meshes->parts->texture, 1, material);
				PopMatrix();
				PushMatrix();
				marker->icon->Animate((Motion *)marker->iconAnim, marker->progress);
				LoadMatrix(marker->icon->matrices->m);
				TranslateTransformed(marker->icon->meshes->nodeMatrix.m);
				SetTranslateTransformedCoord(&marker->icon->meshes->sphere.x);
				SetTranslateTransformedCoord(marker->icon->meshes->nodeMatrix.m);
				Scale(0.3f, 0.3f, 0.3f);
				TranslateTransformed(marker->icon->meshes->nodeMatrix.m);
				TranslateTransformed(&marker->icon->meshes->sphere.x);
				StoreMatrix(marker->icon->matrices->m);
				if (marker->character >= 24 && HostCustomCharIconId(marker->character) < 0) HostCustomCharBeginIcon(marker->character);
				marker->icon->DrawAt(marker->icon);
				if (marker->character >= 24 && HostCustomCharIconId(marker->character) < 0) HostCustomCharEndIcon();
				PopMatrix();
			}
		}
		if (this->frameB != NULL) {
			PushMatrix();
			this->frameB->Draw(this->markers[0].animation, this->leader);
			PopMatrix();
		}
		g_lightStack.PopPart();
		PopMatrix();
		g_pMGameGLInterface->SetDepthBias(0.0f);
		if (g_alphaBlendEnabled != blend) {
			g_alphaBlendEnabled = blend;
			g_pMGameGLInterface->setAlphaBlendEnabled(blend);
		}
		break;
	}
	case 2:
	case 7:
		this->m_fZ = 0.9f;
		break;
	}	}
}

// 0x0010B720 is the scalar deleting destructor (slot 0), generated here.

// Address: 0x0010B720
// Status: matching
// CRaceMarkers::`scalar_deleting_destructor', generated with the vtable.
