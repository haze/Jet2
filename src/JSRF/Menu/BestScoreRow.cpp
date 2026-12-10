/* JSRF Decompilation: JSRF/Menu/BestScoreRow.cpp
Object 0x0011EDA0-0x0011F3BD: the best-score row CBestScoreRow (vtable 0x001D8F20) of the full
garage menu in original address order: the destructor (a store of the vtable and a jump to the
base destructor), Exec0Default (slot 1), DrawListDefault (slot 3), the split of the time
SplitTime, the constructor (it stores the vtable at 0x0011F1F7; the exception handler 0x0018A138
serves it) and the scalar deleting destructor (slot 0).
*/

#include "BestScoreRow.hpp"
#include "../Core/CustomCharacters.hpp"
#include "../Files/Files.hpp"
#include "../Files/Language.hpp"

// The graphics interface's vtable is read again at every call.

// Address: 0x0011F1C0
// Status: matching
// Reads the best score of the rank (counted from 1) of the test run on the stage, and
// makes the frame of the row and the portrait of the character who made it (grown to 0.45 around
// its centre and placed at the place of the row; the matrix is kept for drawing).
// The order of the copies out of the save data (character first, the day through a local before the
// score) is needed for the register use of the original.
CBestScoreRow::CBestScoreRow(CActBase * lpParent, eACTID ActID, eACTFLAG ActFlag, int rank, int testRun, UINT stgIndex) :
	CActBase(lpParent, ActID, ActFlag) {
	g_lpActMan->GetAction(eACTID_ROBOYMENUFULL);
	STestRunScoreUnpacked best;
	this->stage = stgIndex;
	this->kind = testRun;
	this->row = rank - 1;
	this->stageId = g_iStageIndexToId[stgIndex];
	g_SaveData.GetHighScore(this->stageId, (eTESTRUN)testRun, rank - 1, &best);
	this->character = best.m_Character;
	this->scoreRank = best.m_dwScoreRank;
	this->timeRank = best.m_dwTimeRank;
	int day = best.m_dwDay;
	this->score = best.m_dwScore;
	this->date = (best.m_dwMonth << 16) | (day & 0xFFFF);
	this->frames = best.m_dwScore;
	this->SplitTime();
	this->rowFrame = NULL;
	this->position.x = -32.0f;
	this->position.y = 24.0f;
	this->position.z = 1220.0f;
	this->state = 0;
	this->timer_MAYBE = 0;
	this->rowFrame = (Progress *)FileGet(eFILETYPE_GARAGE, 0, 2, this->row + 0xE);
	if (this->rowFrame != NULL) {
		this->rowFrame->flags &= ~1;
		this->rowFrame->flags &= ~8;
	}
	int disp = this->character < 24 ? (int)someCharIdMapping[this->character] : HostCustomCharBaseDisplayId(this->character);
	this->portrait = (Progress *)FileGet(eFILETYPE_GARAGE, 0, 2, disp + 0x1D);
	if (this->portrait != NULL) {
		this->portrait->flags &= ~1;
		this->portrait->flags &= ~8;
		PushIdentityMatrix();
		TranslateTransformed((float *)&this->portrait->meshes->nodeMatrix);
		SetTranslateTransformedCoord(&g_bestScorePlaces[this->row].x);
		SetTranslateTransformedCoord((float *)&this->portrait->meshes->nodeMatrix);
		Scale(0.45f, 0.45f, 0.45f);
		TranslateTransformed((float *)&this->portrait->meshes->nodeMatrix);
		StoreMatrix(this->matrix);
		PopMatrix();
	}
}

// Address: 0x0011EDA0
// Status: matching
// Not declared in the original: the implicit destructor (the vtable store and the base destructor).
CBestScoreRow::~CBestScoreRow() {
}

// Address: 0x0011EDB0
// Status: matching
// Starts the row: the state goes from 0 or 1 to 3. (The menu is looked up and not used.)
void CBestScoreRow::Exec0Default() {
	g_lpActMan->GetAction(eACTID_ROBOYMENUFULL);
	if (this->state <= 1) {
		this->state = 3;
	}
}

// Address: 0x0011EDE0
// Status: matching
// Draws the portrait of the character with the frame behind it, then on the line of the row (55.2
// apart) the label of the rank (right aligned at 320), the name of the character, the score (points
// for Jet Tech, minutes, seconds and hundredths for the other runs; right aligned at 480) and its
// grade (right aligned at 576).
void CBestScoreRow::DrawListDefault(unsigned phase) {
	switch (phase) {
	case 0:
	case 8: {
		char text[256];
		g_pMGameGLInterface->SetDepthBias(-25.0f);
		PushIdentityMatrix();
		SetTranslateTransformedCoord(&this->position.x);
		PushMatrix();
		MultiMatrix(this->matrix);
		if (this->portrait) {
			this->portrait->Draw(0, 0);
		}
		PopMatrix();
		PushMatrix();
		if (this->rowFrame) {
			this->rowFrame->Draw(0, 0);
		}
		PopMatrix();
		PopMatrix();
		g_pMGameGLInterface->SetDepthBias(0.0f);
		float labelWidth = TextStringWidth(0.65f, g_bestScoreRankLabels[this->row]);
		drawText(320.0f - labelWidth, (float)this->row * 55.2f + 128.5f, 1.1f, 0xFFFFFFFF, 0.65f, 0.65f, g_bestScoreRankLabels[this->row]);
		const char * bname = this->character < 24 ? charNames[g_Language.Get()][this->character] : HostCustomCharName(this->character);
		drawText(340.0f, (float)this->row * 55.2f + 102.0f, 1.1f, 0xFF000000, 0.65f, 0.65f, (char *)bname);
		if (this->kind != 1) {
			wsprintf(text, "%02d:%02d:%02d", this->minutes, this->seconds, this->hundredths);
			float scoreWidth = TextStringWidth(0.65f, text);
			drawText(480.0f - scoreWidth, (float)this->row * 55.2f + 124.0f, 1.1f, 0xFF000000, 0.65f, 0.65f, text);
			float width = TextStringWidth(0.65f, g_lpszTestRunRankNames[g_Language.Get()][this->timeRank]);
			drawText(576.0f - width, (float)this->row * 55.2f + 124.0f, 1.1f, 0xFF000000, 0.65f, 0.65f, g_lpszTestRunRankNames[g_Language.Get()][this->timeRank]);
		} else {
			wsprintf(text, "%07dpts", this->score);
			float scoreWidth = TextStringWidth(0.65f, text);
			drawText(480.0f - scoreWidth, (float)this->row * 55.2f + 124.0f, 1.1f, 0xFF000000, 0.65f, 0.65f, text);
			float width = TextStringWidth(0.65f, g_lpszTestRunRankNames[g_Language.Get()][this->scoreRank]);
			drawText(576.0f - width, (float)this->row * 55.2f + 124.0f, 1.1f, 0xFF000000, 0.65f, 0.65f, g_lpszTestRunRankNames[g_Language.Get()][this->scoreRank]);
		}
	}
	case 7:
		this->m_fZ = 1.0f;
		break;
	}
}

// Address: 0x0011F120
// Status: matching
// Splits the score of a time (frames at 60 per second, kept between 0 and an hour) into minutes,
// seconds and hundredths.
void CBestScoreRow::SplitTime() {
	float time = (float)this->frames * (1.0f / 60.0f);
	if (time < 0.0f) {
		time = 0.0f;
	} else if (time > 3600.0f) {
		time = 3600.0f;
	}
	UINT whole = tint(time);
	this->minutes = whole / 60;
	this->seconds = whole % 60;
	this->hundredths = tint((time - (float)whole) * 100.0f);
}

// Address: 0x0011F3A0
// Status: matching
// CBestScoreRow::`scalar_deleting_destructor', generated with the vtable.

extern char * g_testRunRankNamesJapanese[8];

extern char * g_testRunRankNamesEnglish[8];

extern char * g_testRunRankNamesFrench[8];

extern char * g_testRunRankNamesGerman[8];

extern char * g_testRunRankNamesSpanish[8];

// Address: 0x00225A8C
char * g_bestScoreRankLabels[5] = {
	"1st",
	"2nd",
	"3rd",
	"4th",
	"5th"
};

// Address: 0x00225AA0
D3DVECTOR g_bestScorePlaces[5] = { { 30.527334f, -11.30529f, -0.190021f }, { 30.527334f, -16.805288f, -0.190021f }, { 30.527334f, -22.305288f, -0.190021f }, { 30.527334f, -27.805288f, -0.190021f }, { 30.527334f, -33.30529f, -0.190021f } };

