/* Object 0x0010B740-0x0010C27F: race progress markers, stored as parallel arrays.
   The original leaves +0xA8 uninitialized. */
#include "CLapMarkers.hpp"
#include "../Core/CustomCharacters.hpp"
#include "../Files/Files.hpp"

static UINT LapMarkerIconId(int displayId) {
	if (displayId >= 0 && displayId < 24) return charIdToIcon_MAYBE[displayId];
	int custom = HostCustomCharIconId(displayId);
	if (custom >= 0) return (UINT)custom;
	int base = HostCustomCharBaseDisplayId(displayId);
	return charIdToIcon_MAYBE[(base >= 0 && base < 24) ? base : 0];
}
#include "../Player/CPlayer.hpp"

extern BOOL g_alphaBlendEnabled;

// Address: 0x0010B740
// Status: matching
// The choice between the two kind loops is a second switch (cases 5 and 6, default), as in
// CPlayerBadges: an if on the same value lets VC7 thread the slot switch's cases past the test.
// Sets the slot of each marker by the kind of game (global 0x1BA), then the kind of each marker:
// from the characters of the players (kinds 5 and 6) or from globals 0x1BC-0x1BF.
CLapMarkers::CLapMarkers(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, eACTID ownerId) :
	CActBase(lpParent, ActID, ActFlag) {
	UINT players;
	UINT empty;
	this->ownerId = ownerId;
	for (int i = 0; i < 4; i++) {
		this->sprites[i] = NULL;
		this->icons[i] = NULL;
		this->animations[i] = NULL;
		this->iconAnims[i] = NULL;
		this->progress[i] = 0.0f;
		this->colours[i] = 0;
		this->characters[i] = 0;
		this->kinds[i] = 0;
		this->slots[i] = 0;
		this->players[i] = 0;
	}
	this->frame = NULL;
	this->position[0] = -32.0f;
	this->position[1] = 24.0f;
	this->position[2] = 1220.0f;
	this->versusMode_MAYBE = g_lpActMan->GetGlobal((eGLOBAL)0x1B6);
	this->versusOption_MAYBE = g_lpActMan->GetGlobal((eGLOBAL)0x1B8);
	this->gameKind_MAYBE = g_lpActMan->GetGlobal((eGLOBAL)0x1BA);
	switch ((int)this->gameKind_MAYBE) {
	case 0:
	case 5:
		this->slots[0] = 0;
		this->slots[1] = 0;
		this->slots[2] = 0;
		this->slots[3] = 0;
		break;
	case 1:
		this->slots[0] = 1;
		this->slots[1] = 1;
		this->slots[2] = this->slots[3] = 2;
		break;
	case 2:
		this->slots[0] = 1;
		this->slots[1] = 2;
		this->slots[2] = 1;
		this->slots[3] = 2;
		break;
	case 3:
		this->slots[0] = 1;
		this->slots[1] = 2;
		this->slots[3] = 1;
		this->slots[2] = 2;
		break;
	}
	switch (this->gameKind_MAYBE) {
	case 5:
	case 6:
		players = 0;
		empty = 0;
		for (int i = 0; i < 4; i++) {
			int character = (int)g_lpActMan->GetGlobal((eGLOBAL)(eGLOBAL_CHARID_P1 + i));
			if (character >= 0) {
				switch (players) {
				case 1:
					this->kinds[i] = 2;
					break;
				case 2:
					this->kinds[i] = 3;
					break;
				case 3:
					this->kinds[i] = 4;
					break;
				default:
					this->kinds[i] = 1;
					break;
				}
				players++;
			} else {
				if (this->gameKind_MAYBE == 5 && empty > 0) {
					this->kinds[i] = 0;
				} else {
					this->kinds[i] = 5;
				}
				empty++;
			}
		}
		break;
	default:
		for (int i = 0; i < 4; i++) {
			switch (g_lpActMan->GetGlobal((eGLOBAL)(0x1BC + i))) {
			case 3:
				this->kinds[i] = 3;
				break;
			case 0:
				this->kinds[i] = 5;
				break;
			case 1:
				this->kinds[i] = 1;
				break;
			case 2:
				this->kinds[i] = 2;
				break;
			case 4:
				this->kinds[i] = 4;
				break;
			case 0xFFFFFFFF:
				this->kinds[i] = 0;
				break;
			}
		}
		break;
	}
	this->frame = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x8F);
	if (this->frame != NULL) {
		this->frame->flags &= ~1;
		this->frame->flags |= 1;
		this->frame->flags &= ~8;
	}
	this->phase = 0;
}

// Address: 0x0010BA40
// Status: matching
CLapMarkers::~CLapMarkers() {}

// Address: 0x0010BA50
// Status: matching
// Phase 0 counts the players that have a character (all the controllers with the same flag of the
// mission, or the cameras allocated) and, once every marker has one, moves the used markers to the
// front and goes to phase 1; phase 1 makes the plates and the icons; phase 2 follows
// each player's clamped section and lap over the total race length.
void CLapMarkers::Exec0Default() {
	int found = 0;
	int multiple = 0;
	switch (this->phase) {
	case 2: {
		int lapLength = g_RacePathManager.getLapLength_MAYBE();
		for (int i = 0; i < 4; i++) {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(this->players[i] + eACTID_SOMEPLAYERSTATE_MIN));
			if (state != NULL) {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
				if (player != NULL && player->racePathMember != NULL) {
					int section = clamp(player->racePathMember->section, 0, lapLength);
					if (player->racePathMember->lap < 0) {
						this->progress[i] = 0.0f;
					} else if (player->racePathMember->lap >= (int)this->laps) {
						this->progress[i] = 1.0f;
					} else {
						this->progress[i] = (float)(player->lap * lapLength + section) / this->raceLength;
					}
				}
			}
		}

		break;
	}
	case 1: {
		for (int i = 0; i < 4; i++) {
			switch (this->kinds[i]) {
			case 1:
				this->sprites[i] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x88);
				this->colours[i] = 0xFFFA9C37;
				break;
			case 2:
				this->sprites[i] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x89);
				this->colours[i] = 0xFFB4D400;
				break;
			case 3:
				this->sprites[i] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x8A);
				this->colours[i] = 0xFF007DB8;
				break;
			case 4:
				this->sprites[i] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x8B);
				this->colours[i] = 0xFF00AB4A;
				break;
			case 5:
				this->sprites[i] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x8C);
				this->colours[i] = 0xFFFF6400;
				break;
			case 6:
				this->sprites[i] = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x8D);
				this->colours[i] = 0xFF00FFFF;
				break;
			}
			if (this->slots[i] == 1) {
				this->colours[i] = 0xFFDCB400;
			} else if (this->slots[i] == 2) {
				this->colours[i] = 0xFF009696;
			}
			this->icons[i] = (Progress *)FileGet(eFILETYPE_CHARICON, LapMarkerIconId(this->characters[i]), 0, 0);
			if (this->icons[i] != NULL) {
				this->icons[i]->flags &= ~1;
				this->icons[i]->flags |= 1;
				this->icons[i]->flags &= ~8;
			}
			if (this->sprites[i] != NULL) {
				this->sprites[i]->flags &= ~1;
				this->sprites[i]->flags |= 1;
				this->sprites[i]->flags &= ~8;
			}
		}
		this->phase = 2;
		break;
	}
	case 0: {
		CMission * mission = (CMission *)g_lpActMan->GetAction(eACTID_MISSION);
		if (mission != NULL && (multiple = mission->layout->multipleControllers) != 0) {
			switch ((int)this->gameKind_MAYBE) {
			case 5:
				this->playerCount = 2;
				break;
			case 6:
				this->playerCount = 4;
				break;
			default:
				this->playerCount = g_lpActMan->GetGlobal(eGLOBAL_NUMBEROFPLAYERCAMERASALLOCATED);
				break;
			}
		} else {
			this->playerCount = 4;
		}
		for (int i = 0; i < 4; i++) {
			CPlayerInput * state = (CPlayerInput *)g_lpActMan->GetAction((eACTID)(i + eACTID_SOMEPLAYERSTATE_MIN));
			if (state != NULL) {
				CPlayer * player = (CPlayer *)g_lpActMan->GetAction(state->childActID);
				if (player != NULL) {
					this->characters[i] = player->charID < 24 ? someCharIdMapping[player->charID] : (ePLAYERCHARID)player->charID;
					this->players[i] = player->controllerIndex;
					found++;
				}
			}
		}
		if (found == this->playerCount && this->playerCount != 0 && found != 0) {
			this->phase = 1;
			if (multiple == 0 || (int)this->playerCount <= 2) {
				this->layout = 0;
			} else {
				this->layout = 1;
			}
			if (this->layout == 0) {
				this->yOffset = -18.7013f;
				this->animations[0] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x22);
				this->iconAnims[0] = FileGet(eFILETYPE_SPRNORM, 0, 2, 0x1A);
				this->animations[1] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x23);
				this->iconAnims[1] = FileGet(eFILETYPE_SPRNORM, 0, 2, 0x1B);
				this->animations[2] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x24);
				this->iconAnims[2] = FileGet(eFILETYPE_SPRNORM, 0, 2, 0x1C);
				this->animations[3] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x25);
				this->iconAnims[3] = FileGet(eFILETYPE_SPRNORM, 0, 2, 0x1D);
			} else if (this->layout == 1) {
				this->yOffset = 0.0f;
				this->animations[0] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x1E);
				this->iconAnims[0] = FileGet(eFILETYPE_SPRNORM, 0, 2, 0x16);
				this->animations[1] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x1F);
				this->iconAnims[1] = FileGet(eFILETYPE_SPRNORM, 0, 2, 0x17);
				this->animations[2] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x20);
				this->iconAnims[2] = FileGet(eFILETYPE_SPRNORM, 0, 2, 0x18);
				this->animations[3] = (Motion *)FileGet(eFILETYPE_SPRNORM, 0, 2, 0x21);
				this->iconAnims[3] = FileGet(eFILETYPE_SPRNORM, 0, 2, 0x19);
			}
			for (int i = 0; i < 4; i++) {
				if (this->kinds[i] != 0) {
					for (int n = 0; n < i; n++) {
						if (this->kinds[n] == 0) {
							this->kinds[n] = this->kinds[i];
							this->slots[n] = this->slots[i];
							this->characters[n] = this->characters[i];
							this->players[n] = this->players[i];
							this->kinds[i] = 0;
							this->slots[i] = 0;
							this->characters[i] = 0;
							this->players[i] = 0;
							break;
						}
					}
				}
			}
			MissionStats missionBlock;
			FillPauseSummary(&missionBlock);
			this->laps = missionBlock.pauseOptions->pauseGameType;
			if (this->laps == 0) this->laps = 3;
			this->raceLength = (float)(g_RacePathManager.getLapLength_MAYBE() * this->laps);
			if (this->gameKind_MAYBE == 5) {
				this->kinds[1] = 5;
				this->layout = 0;
			}
		}
		break;
	}
	}
}

// Address: 0x0010BF90
// Status: matching
// Draws each plate tinted with its player colour and the character icon at the
// player's progress, then draws the common frame.
void CLapMarkers::DrawListDefault(unsigned phase) {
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

		for (int i = 0; i < 4; i++) {
			if (this->sprites[i] != NULL && this->icons[i] != NULL && this->kinds[i] != 0) {
				DWORD material;
				PushMatrix();
				g_pMGameGLInterface->GetMaterialPart(this->sprites[i]->meshes->parts->texture, 1, &material);
				g_pMGameGLInterface->SetMaterialPart(this->sprites[i]->meshes->parts->texture, 1, this->colours[i]);
				this->sprites[i]->Draw(this->animations[i], this->progress[i]);
				g_pMGameGLInterface->SetMaterialPart(this->sprites[i]->meshes->parts->texture, 1, material);
				PopMatrix();
				PushMatrix();
				this->icons[i]->Animate((Motion *)this->iconAnims[i], this->progress[i]);
				LoadMatrix(this->icons[i]->matrices->m);
				TranslateTransformed(this->icons[i]->meshes->nodeMatrix.m);
				SetTranslateTransformedCoord(&this->icons[i]->meshes->sphere.x);
				SetTranslateTransformedCoord(this->icons[i]->meshes->nodeMatrix.m);
				Scale(0.3f, 0.3f, 0.3f);
				TranslateTransformed(this->icons[i]->meshes->nodeMatrix.m);
				TranslateTransformed(&this->icons[i]->meshes->sphere.x);
				StoreMatrix(this->icons[i]->matrices->m);
				if (this->characters[i] >= 24 && HostCustomCharIconId(this->characters[i]) < 0) HostCustomCharBeginIcon(this->characters[i]);
				this->icons[i]->DrawAt(this->icons[i]);
				if (this->characters[i] >= 24 && HostCustomCharIconId(this->characters[i]) < 0) HostCustomCharEndIcon();
				PopMatrix();
			}
		}
		if (this->frame != NULL) {
			PushMatrix();
			TranslateY(this->yOffset);
			this->frame->Draw(NULL, 0.0f);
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

// Address: 0x0010C260
// Status: matching
// Symbol: ??_GCLapMarkers@@UAEPAXI@Z
