/* JSRF Decompilation: JSRF/Hud/CPlayerBadges.cpp
Object 0x0010C280-0x0010CF6D: the action CPlayerBadges (vtable 0x001D22E0,
16 slots; the exception handler 0x00189C28 serves its constructor and its destructor), and the
remainder-of-ten function in front of its constructor.

*/

#include <string.h>
#include "CPlayerBadges.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Core/CustomCharacters.hpp"
#include "../Files/Files.hpp"

static UINT BadgeIconId(int displayId) {
	if (displayId >= 0 && displayId < 24) return charIdToIcon_MAYBE[displayId];
	int custom = HostCustomCharIconId(displayId);
	if (custom >= 0) return (UINT)custom;
	int base = HostCustomCharBaseDisplayId(displayId);
	return charIdToIcon_MAYBE[(base >= 0 && base < 24) ? base : 0];
}

// Address: 0x0010C280
// Status: matching
// Not `%`: VC7 divides by the magic number and multiplies back.
int CPlayerBadges::RemainderOfTen(int number) {
	return number - number / 10 * 10;
}

// Address: 0x0010C2B0
// Status: matching
// The choice between the two badge-type loops is a second switch (cases 5 and 6, default): an if
// on the same value lets VC7 thread the first switch's cases past the test, which changes the
// block layout and the registers of the whole function. The compiler keeps the player counter in the
// stack slot of the dead parameter ActFlag; absent players are counted in ebp.
// Sets the kind of each badge by the kind of game (global 0x1BA), then the type of each badge:
// from the characters of the players (kinds 5 and 6) or from globals 0x1BC-0x1BF.
CPlayerBadges::CPlayerBadges(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, eACTID ownerId) :
	CActBase(lpParent, ActID, ActFlag) {
	this->ownerId = ownerId;
	this->quad = NULL;
	this->shownFlag_MAYBE = 0;
	this->foundCount_MAYBE = 0;
	this->position[0] = -32.0f;
	this->position[1] = 24.0f;
	this->position[2] = 1220.0f;
	memset(this->badges, 0, sizeof(this->badges));
	this->versusMode_MAYBE = g_lpActMan->GetGlobal((eGLOBAL)0x1B6);
	this->versusOption_MAYBE = g_lpActMan->GetGlobal((eGLOBAL)0x1B8);
	this->gameKind_MAYBE = g_lpActMan->GetGlobal((eGLOBAL)0x1BA);
	switch (this->gameKind_MAYBE) {
	case 0:
	case 5:
		this->badges[0].kind = 0;
		this->badges[1].kind = 0;
		this->badges[2].kind = 0;
		this->badges[3].kind = 0;
		break;
	case 1:
		this->badges[0].kind = 1;
		this->badges[1].kind = 1;
		this->badges[2].kind = 2;
		this->badges[3].kind = 2;
		break;
	case 2:
		this->badges[0].kind = 1;
		this->badges[1].kind = 2;
		this->badges[2].kind = 1;
		this->badges[3].kind = 2;
		break;
	case 3:
		this->badges[0].kind = 1;
		this->badges[1].kind = 2;
		this->badges[2].kind = 2;
		this->badges[3].kind = 1;
		break;
	case 4:
		this->badges[0].kind = 1;
		this->badges[1].kind = 2;
		this->badges[2].kind = 2;
		this->badges[3].kind = 2;
		break;
	}
	switch (this->gameKind_MAYBE) {
	case 5:
	case 6: {
		int found = 0;
		UINT absent = 0;
		for (int i = 0; i < 4; i++) {
			int character = (int)g_lpActMan->GetGlobal((eGLOBAL)(eGLOBAL_CHARID_P1 + i));
			if (character >= 0) {
				switch (found) {
				case 1:
					this->badges[i].type = 2;
					break;
				case 2:
					this->badges[i].type = 3;
					break;
				case 3:
					this->badges[i].type = 4;
					break;
				default:
					this->badges[i].type = 1;
					break;
				}
				found++;
			} else {
				if (this->gameKind_MAYBE == 5 && absent > 0) {
					this->badges[i].type = 0;
				} else {
					this->badges[i].type = 5;
				}
				absent++;
			}
		}
		break;
	}
	default:
		for (int i = 0; i < 4; i++) {
			DWORD value = g_lpActMan->GetGlobal((eGLOBAL)(0x1BC + i));
			switch (value) {
			case 0:
				this->badges[i].type = 5;
				break;
			case 1:
				this->badges[i].type = 1;
				break;
			case 2:
				this->badges[i].type = 2;
				break;
			case 3:
				this->badges[i].type = 3;
				break;
			case 4:
				this->badges[i].type = 4;
				break;
			case 0xFFFFFFFF:
				this->badges[i].type = 0;
				break;
			}
		}
		break;
	}
	g_drawFactory->createChild(8, 0, &this->quad);
	this->texIndex = g_textureSlots.getTexIndex((UINT)FileGet(eFILETYPE_SPRNORM, 0, 0, 0));
	this->phase = 0;
}

// Address: 0x0010C5B0
// Status: matching
CPlayerBadges::~CPlayerBadges() {
	if (this->quad != NULL) {
		this->quad->Release();
		this->quad = NULL;
	}
}

// Address: 0x0010C610
// Status: matching
// Phase 0 counts the players that have a character (all the controllers with the same flag of the
// mission, or the cameras allocated) and, once every badge has one, moves the used badges to the
// front and goes to phase 1; phase 1 makes the plates, the icons and the quads of the digits;
// phase 2 follows the number (the score of the player, or the tags it has painted).
void CPlayerBadges::Exec0Default() {
	int found = 0;
	int multiple = 0;
	switch (this->phase) {
	case 2:
			for (int i = 0; i < 4; i++) {
				PlayerBadge * badge = &this->badges[i];
				if (badge->type != 0) {
					if (this->versusMode_MAYBE == 2 || this->versusMode_MAYBE == 5) {
						badge->number = PlayerFlagCount(badge->player);
					} else if (this->versusMode_MAYBE == 3) {
						badge->number = g_lpTagManager.countTagsByPlayer(badge->player, 0);
					}
					badge->number = clamp(badge->number, 0, 99);
				}
			}
		break;
	case 1:
			for (int i = 0; i < 4; i++) {
				PlayerBadge * badge = &this->badges[i];
				switch (badge->type) {
				case 1:
					badge->sprite = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x81);
					badge->colour = 0xFFFA9C37;
					break;
				case 2:
					badge->sprite = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x82);
					badge->colour = 0xFFB4D400;
					break;
				case 3:
					badge->sprite = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x83);
					badge->colour = 0xFF007DB8;
					break;
				case 4:
					badge->sprite = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x84);
					badge->colour = 0xFF00AB4A;
					break;
				case 5:
				case 7:
					badge->sprite = (Progress *)FileGet(eFILETYPE_SPRNORM, 0, 1, 0x85);
					badge->colour = 0xFFFF6400;
					break;
				}
				if (badge->kind == 1) {
					badge->colour = 0xFFDCB400;
				} else if (badge->kind == 2) {
					badge->colour = 0xFF009696;
				}
				badge->position[0] = g_badgePlateOffsets[i + this->layout * 4][0];
				badge->position[1] = g_badgePlateOffsets[i + this->layout * 4][1];
				badge->position[2] = g_badgePlateOffsets[i + this->layout * 4][2];
				badge->position[3] = g_badgeIconOffsets[i + this->layout * 4][0];
				badge->position[4] = g_badgeIconOffsets[i + this->layout * 4][1];
				badge->position[5] = g_badgeIconOffsets[i + this->layout * 4][2];
				badge->icon = (Progress *)FileGet(eFILETYPE_CHARICON, BadgeIconId(badge->character), 0, 0);
				if (badge->sprite != NULL) {
					badge->sprite->flags &= ~1;
					badge->sprite->flags |= 1;
					badge->sprite->flags &= ~8;
				}
				if (badge->icon != NULL) {
					badge->icon->flags &= ~1;
					badge->icon->flags |= 1;
					badge->icon->flags &= ~8;
				}
				for (int v = 0; v < 4; v++) {
					badge->digits[0][v].colour = 0xFFFFFFFF;
					badge->digits[0][v].specular_MAYBE = 0xFFFFFF;
					badge->digits[1][v].colour = 0xFFFFFFFF;
					badge->digits[1][v].specular_MAYBE = 0xFFFFFF;
				}
			}
			this->phase = 2;
		break;
	case 0:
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
					this->badges[i].character = player->charID < 24 ? someCharIdMapping[player->charID] : (ePLAYERCHARID)player->charID;
					this->badges[i].player = player->controllerIndex;
					found++;
				}
			}
		}
		if (found == this->players && found != 0 && this->players != 0) {
			this->phase = 1;
			if (this->gameKind_MAYBE != 5) {
				if (this->players > 1) {
					this->layout = this->players - 2;
				}
			} else {
				this->layout = 3;
			}
			if (multiple == 0) {
				if (this->versusMode_MAYBE == 5) {
					this->badges[0].type = 1;
					this->badges[1].type = 7;
					this->badges[2].type = 7;
					this->badges[3].type = 7;
				}
				this->badges[0].kind = 1;
				this->badges[1].kind = 2;
				this->badges[2].kind = 2;
				this->badges[3].kind = 2;
				this->layout = 3;
			}
			for (int i = 0; i < 4; i++) {
				if (this->badges[i].type != 0) {
					for (int n = 0; n < i; n++) {
						if (this->badges[n].type == 0) {
							this->badges[n].type = this->badges[i].type;
							this->badges[n].kind = this->badges[i].kind;
							this->badges[n].character = this->badges[i].character;
							this->badges[n].player = this->badges[i].player;
							this->badges[i].type = 0;
							this->badges[i].kind = 0;
							this->badges[i].player = 0;
							this->badges[i].character = -1;
							break;
						}
					}
				}
			}
		}
		break;
	}
}

// Address: 0x0010CA60
// Status: matching
// Quality: stand-in (the scaled place computed twice into float locals, for the order of the stores)
// Draws the badges in phase 2: the plate tinted with the colour of the badge, the icon of the
// character scaled down beside it, and the two digits of the number from the quad object.
// The corners of a digit are written from the first one, which keeps y in its stack slot ahead of
// the vertex and copies it as a word. The scaled place in float locals, each product in
// parentheses, is four entries per digit without code: with them the 81-entry scheduling region
// ends behind the second digit's fxch, and the argument of RemainderOfTen is pushed among its stores.
void CPlayerBadges::DrawListDefault(unsigned phase) {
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
		g_pMGameGLInterface->SetDepthBias(-22.0f);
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
			PlayerBadge * badge = &this->badges[i];
			if (badge->sprite != NULL && badge->icon != NULL && badge->type != 0) {
				DWORD material;
				PushMatrix();
				g_pMGameGLInterface->GetMaterialPart(badge->sprite->meshes->parts->texture, 1, &material);
				g_pMGameGLInterface->SetMaterialPart(badge->sprite->meshes->parts->texture, 1, badge->colour);
				SetTranslateTransformed(badge->position[0], badge->position[1], badge->position[2] + 0.5f);
				badge->sprite->Draw(NULL, 0.0f);
				g_pMGameGLInterface->SetMaterialPart(badge->sprite->meshes->parts->texture, 1, material);
				PopMatrix();
				PushMatrix();
				TranslateTransformed(badge->icon->meshes->nodeMatrix.m);
				SetTranslateTransformed(badge->position[3], badge->position[4], badge->position[5]);
				SetTranslateTransformedCoord(badge->icon->meshes->nodeMatrix.m);
				Scale(0.3f, 0.3f, 0.3f);
				TranslateTransformed(badge->icon->meshes->nodeMatrix.m);
				if (badge->character >= 24 && HostCustomCharIconId(badge->character) < 0) HostCustomCharBeginIcon(badge->character);
				badge->icon->Draw(NULL, 0.0f);
				if (badge->character >= 24 && HostCustomCharIconId(badge->character) < 0) HostCustomCharEndIcon();
				PopMatrix();
				if (this->quad != NULL) {
					if (g_texIndexPerStage[1] != -1) {
						g_texIndexPerStage[1] = -1;
						g_pMGameGLInterface->setTextureByIndex(1, -1);
					}
					if (g_texIndexPerStage[0] != this->texIndex) {
						g_texIndexPerStage[0] = this->texIndex;
						g_pMGameGLInterface->setTextureByIndex(0, this->texIndex);
					}
					if (this->quad->BeginBatch() >= 0) {
						float x = (badge->position[0] * 10.0f);
						float y = -(badge->position[1] * 10.0f);
						badge->digits[0][0].x = x + 16.0f;
						badge->digits[0][0].y = y - 4.0f;
						badge->digits[0][1].x = badge->digits[0][0].x + 16.0f;
						badge->digits[0][1].y = badge->digits[0][0].y;
						badge->digits[0][2].x = badge->digits[0][0].x;
						badge->digits[0][2].y = badge->digits[0][0].y + 19.0f;
						badge->digits[0][3].x = badge->digits[0][1].x;
						badge->digits[0][3].y = badge->digits[0][2].y;
						badge->digits[0][0].u = g_hudDigitGlyphs[badge->number / 10].u0;
						badge->digits[0][0].v = g_hudDigitGlyphs[badge->number / 10].v0;
						badge->digits[0][1].u = g_hudDigitGlyphs[badge->number / 10].u1;
						badge->digits[0][1].v = g_hudDigitGlyphs[badge->number / 10].v0;
						badge->digits[0][2].u = g_hudDigitGlyphs[badge->number / 10].u0;
						badge->digits[0][2].v = g_hudDigitGlyphs[badge->number / 10].v1;
						badge->digits[0][3].u = g_hudDigitGlyphs[badge->number / 10].u1;
						badge->digits[0][3].v = g_hudDigitGlyphs[badge->number / 10].v1;
						this->quad->WriteQuad(badge->digits[0], FALSE);
						float x2 = (badge->position[0] * 10.0f);
						float y2 = -(badge->position[1] * 10.0f);
						badge->digits[1][0].x = x2 + 32.0f;
						badge->digits[1][0].y = y2 - 4.0f;
						badge->digits[1][1].x = badge->digits[1][0].x + 16.0f;
						badge->digits[1][1].y = badge->digits[1][0].y;
						badge->digits[1][2].x = badge->digits[1][0].x;
						badge->digits[1][2].y = badge->digits[1][0].y + 19.0f;
						badge->digits[1][3].x = badge->digits[1][1].x;
						badge->digits[1][3].y = badge->digits[1][2].y;
						int digit = this->RemainderOfTen(badge->number);
						badge->digits[1][0].u = g_hudDigitGlyphs[digit].u0;
						badge->digits[1][0].v = g_hudDigitGlyphs[digit].v0;
						badge->digits[1][1].u = g_hudDigitGlyphs[digit].u1;
						badge->digits[1][1].v = g_hudDigitGlyphs[digit].v0;
						badge->digits[1][2].u = g_hudDigitGlyphs[digit].u0;
						badge->digits[1][2].v = g_hudDigitGlyphs[digit].v1;
						badge->digits[1][3].u = g_hudDigitGlyphs[digit].u1;
						badge->digits[1][3].v = g_hudDigitGlyphs[digit].v1;
						this->quad->WriteQuad(badge->digits[1], FALSE);
					}
					this->quad->SetScale(1.4f, 0.0f);
					UINT state = this->quad->EndBatch();
					this->quad->DrawQuads(state);
				}
			}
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

// Address: 0x0010CF50
// Status: matching
// CPlayerBadges::`scalar_deleting_destructor', generated with the vtable.

extern const float g_badgePlateOffsets[16][3];
// Address: 0x001D2160
const float g_badgePlateOffsets[16][3] = { { 25.74f, -41.72f, 0.17f }, { 38.74f, -41.72f, 0.17f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 18.46f, -23.72f, 0.17f }, { 31.46f, -23.72f, 0.17f }, { 44.46f, -23.72f, 0.17f }, { 0.0f, 0.0f, 0.0f }, { 12.74f, -23.72f, 0.17f }, { 25.74f, -23.72f, 0.17f }, { 38.74f, -23.72f, 0.17f }, { 51.74f, -23.72f, 0.17f }, { 12.74f, -41.72f, 0.17f }, { 25.74f, -41.72f, 0.17f }, { 38.74f, -41.72f, 0.17f }, { 51.74f, -41.72f, 0.17f } };

// Address: 0x001D2220
const float g_badgeIconOffsets[16][3] = { { 24.46f, -41.98f, 0.27f }, { 37.46f, -41.98f, 0.27f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 17.18f, -23.98f, 0.27f }, { 30.18f, -23.98f, 0.27f }, { 43.18f, -23.98f, 0.27f }, { 0.0f, 0.0f, 0.0f }, { 11.46f, -23.98f, 0.27f }, { 24.46f, -23.98f, 0.27f }, { 37.46f, -23.98f, 0.27f }, { 50.46f, -23.98f, 0.27f }, { 11.46f, -41.98f, 0.27f }, { 24.46f, -41.98f, 0.27f }, { 37.46f, -41.98f, 0.27f }, { 50.46f, -41.98f, 0.27f } };
