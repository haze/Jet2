/* JSRF Decompilation: JSRF/Hud/ResultGlyph.cpp
The object after CResultCounters: the order the compiler emits CResultCounters in ends there.
*/

#include "CounterWindow.hpp"
#include "CTextRenderer.hpp"
#include "CResultCounters.hpp"
#include "../Mission/CRaceMarkers.hpp"
#include "../Stage/CSysTagManager.hpp"
#include "../Core/CustomCharacters.hpp"
#include "../Files/Language.hpp"
extern char ** charNames[5];
UINT PlayerFlagCount(UINT playerIndex);
void FillTextGlyph(char * str, struct TextGlyph * out);
extern D3DRECT g_resultViewports[];
extern float g_resultDigitX[2];
extern float g_resultRowY[4];

// Address: 0x001101E0
// Status: matching
// The phase-1 loop intentionally writes rows[index], not rows[i], as in the original.
void CResultCounters::Exec0Default() {
	switch (this->state) {
	case 0:
		this->counter = 0;
		this->index = 0;
		this->rows[this->index].state++;
		this->state = 1;
	case 1:
		this->counter++;
		if (this->counter >= 5) {
			this->counter = 0;
			this->index++;
			if (this->index >= this->count-1) {
				this->rows[this->index].state++;
				for (int i=0;i<this->count;i++) this->rows[this->index].state = 2;
				this->ResetRows();
				this->state = 2;
				return;
			} else {
				this->rows[this->index].state++;
				return;
			}
		}
		break;
	case 2: {
		int done = 0;
		for (int i=0;i<this->count;i++) {
			this->StepRow(i);
			if (this->rows[i].state == 3) done++;
		}
		if (done >= this->count) this->state = 3;
		break;
	}
	case 3: break;
	case 4:
		this->SetDelete(this);
		this->SetDeleteChild(this->m_lpChild);
		break;
	}
}

// Address: 0x00110330
// Status: matching
// The digit that slides in is read into a local for its test and its glyph, as
// in CTotalCounter::DrawListDefault: read twice through next[n], the digit
// pointer of the inner loop outweighs the x table and takes its register.
// rows[i] indexing (not a row pointer) gives the row pointer biased to slide; the
// glyph record is 0x30 bytes and glyph/text are function-scope locals.
void CResultCounters::DrawListDefault(unsigned phase) {
	D3DRECT viewport = {0,0,640,480};
	TextGlyph glyph;
	char text[3];
	switch (phase) {
	case 0:
	case 8: {
		if (g_texIndexPerStage[0] != this->texIndex) {
			g_texIndexPerStage[0] = this->texIndex;
			g_pMGameGLInterface->setTextureByIndex(0,this->texIndex);
		}
		if (g_texIndexPerStage[1] != -1) {
			g_texIndexPerStage[1] = -1;
			g_pMGameGLInterface->setTextureByIndex(1,-1);
		}
		if (this->state >= 2) {
			this->quad->SetScale(1.4f,0.0f);
			for (int i=0;i<this->count;i++) {
				if (this->quad->BeginBatch() >= 0) {
					g_pMGameGLInterface->setViewport(&g_resultViewports[i]);
					for (int n=0;n<2;n++) {
						if (this->rows[i].next[n] == -1) {
							short code = (char)this->rows[i].shown[n] - 0x7DB1;
							text[2] = 0;
							text[0] = (char)((unsigned short)code >> 8);
							text[1] = (char)code;
							FillTextGlyph(text, &glyph);
							this->vertices[0].x = g_resultDigitX[n];
							this->vertices[0].y = g_resultRowY[i];
							this->vertices[1].x = glyph.width + this->vertices[0].x;
							this->vertices[1].y = this->vertices[0].y;
							this->vertices[2].x = this->vertices[0].x;
							this->vertices[2].y = glyph.height + this->vertices[0].y;
							this->vertices[3].x = glyph.width + this->vertices[0].x;
							this->vertices[3].y = glyph.height + this->vertices[0].y;
							this->vertices[0].u = glyph.u0;
							this->vertices[0].v = glyph.v0;
							this->vertices[1].u = glyph.u1;
							this->vertices[1].v = glyph.v0;
							this->vertices[2].u = glyph.u0;
							this->vertices[2].v = glyph.v1;
							this->vertices[3].u = glyph.u1;
							this->vertices[3].v = glyph.v1;
							this->quad->WriteQuad(this->vertices,FALSE);
						} else {
							short code = (char)this->rows[i].shown[n] - 0x7DB1;
							text[2] = 0;
							text[0] = (char)((unsigned short)code >> 8);
							text[1] = (char)code;
							FillTextGlyph(text, &glyph);
							this->vertices[0].x = g_resultDigitX[n];
							this->vertices[0].y = g_resultRowY[i] - this->rows[i].slide;
							this->vertices[1].x = glyph.width + this->vertices[0].x;
							this->vertices[1].y = this->vertices[0].y;
							this->vertices[2].x = this->vertices[0].x;
							this->vertices[2].y = glyph.height + this->vertices[0].y;
							this->vertices[3].x = glyph.width + this->vertices[0].x;
							this->vertices[3].y = glyph.height + this->vertices[0].y;
							this->vertices[0].u = glyph.u0;
							this->vertices[0].v = glyph.v0;
							this->vertices[1].u = glyph.u1;
							this->vertices[1].v = glyph.v0;
							this->vertices[2].u = glyph.u0;
							this->vertices[2].v = glyph.v1;
							this->vertices[3].u = glyph.u1;
							this->vertices[3].v = glyph.v1;
							this->quad->WriteQuad(this->vertices,FALSE);
							int next = this->rows[i].next[n];
							if (next <= 9) {
								text[2] = 0;
								short code = (char)next - 0x7DB1;
								text[0] = (char)((unsigned short)code >> 8);
								text[1] = (char)code;
								FillTextGlyph(text, &glyph);
								this->vertices[0].x = g_resultDigitX[n];
								this->vertices[0].y = (glyph.height + g_resultRowY[i]) - this->rows[i].slide;
							this->vertices[1].x = glyph.width + this->vertices[0].x;
							this->vertices[1].y = this->vertices[0].y;
							this->vertices[2].x = this->vertices[0].x;
							this->vertices[2].y = glyph.height + this->vertices[0].y;
							this->vertices[3].x = glyph.width + this->vertices[0].x;
							this->vertices[3].y = glyph.height + this->vertices[0].y;
							this->vertices[0].u = glyph.u0;
							this->vertices[0].v = glyph.v0;
							this->vertices[1].u = glyph.u1;
							this->vertices[1].v = glyph.v0;
							this->vertices[2].u = glyph.u0;
							this->vertices[2].v = glyph.v1;
							this->vertices[3].u = glyph.u1;
							this->vertices[3].v = glyph.v1;
							this->quad->WriteQuad(this->vertices,FALSE);
							}
						}
					}
					this->saved = this->quad->EndBatch();
					this->quad->DrawQuads(this->saved);
				}
			}
		}
		g_pMGameGLInterface->setViewport(&viewport);
		for (int i=0;i<this->count;i++) {
			if (this->rows[i].state >= 1) {
				const char * rname = this->rows[i].character < 24 ? charNames[g_Language.Get()][this->rows[i].character] : HostCustomCharName(this->rows[i].character);
				drawText(170.0f,g_resultRowY[i],1.1f,0xFFFFFFFF,1.0f,1.0f,(char *)rname);
			}
		}
		break;
	}
	case 7:
		this->m_fZ = 1.0f;
		break;
	}
}

// Address: 0x00221764
float g_resultRowX_MAYBE[10] = {
	0.0f, 190.0f, 204.7f, 219.4f, 233.7f, 248.4f,
	230.0f, 260.0f, 290.0f, 320.0f
};

// Address: 0x0018C810
// Status: matching
// Symbol: _$E1
// The viewports of the four rows, made at start-up from the positions of CResultCounters (the image's initializer
// 0x18C810 converts each with _ftol2).
// Address: 0x002588A0
D3DRECT g_resultViewports[4] = {
	{ (LONG)g_resultDigitX[0], (LONG)g_resultRowY[0], (LONG)(g_resultDigitX[1] + 24.0f), (LONG)(g_resultRowY[0] + 26.0f) },
	{ (LONG)g_resultDigitX[0], (LONG)g_resultRowY[1], (LONG)(g_resultDigitX[1] + 24.0f), (LONG)(g_resultRowY[1] + 26.0f) },
	{ (LONG)g_resultDigitX[0], (LONG)g_resultRowY[2], (LONG)(g_resultDigitX[1] + 24.0f), (LONG)(g_resultRowY[2] + 26.0f) },
	{ (LONG)g_resultDigitX[0], (LONG)g_resultRowY[3], (LONG)(g_resultDigitX[1] + 24.0f), (LONG)(g_resultRowY[3] + 26.0f) },
};
