// CompileFlags: /Ogityb2 /GF /GX /Gy
// Layout: stand-in (/Ob2 for this unit alone; a game project is built with one set of flags)
/* JSRF Decompilation: JSRF/Mission/Progress.cpp
This object alone is built with /Ob2 (docs/building.md): it is what inlines ~Progress into the scalar deleting
destructor and keeps the out-of-line copy, and every other function here is the same under it.
Object 0x00044940-0x0004A694: the sun lens-flare action
CLensFlare and CSunFlareSpawner, which creates it; LightStack, the stack
of light settings; CXboxSaveManager, the memory-unit save file code; Progress
and a group of unnamed drawing helpers.

Compile flags: /GF (read-only string pooling) instead of the default /Gf. The
original keeps its string literals in .rdata ("%s%s" at 0x001CAA7C), and only
with read-only literals does VC7 store the drive name "X:\\" as an immediate
(mov dword ptr [esp+n], 0x005C3A58), as CXboxSaveManager does; with /Gf it is
copied from the literal. All other claims of the unit compile the same either
way.

Progress: slots 5 and 6 (0x00047690, 0x00047820) draw through the member
function tables g_progressDrawFuncs and g_progressDrawAtFuncs (.data of this object) by
+0x10. Code that the original repeats inline (the texture of a part,
GetPartTexture, and the drawing kind of the last node, ReadDrawKind) is
written once as a inline helper.
*/

#include <string.h>
#include "../Effect/CLensFlare.hpp"
#include "../Files/SaveData.hpp"
#include "../../MUSASHI/MMath.hpp"
#include "../Effect/LightStack.hpp"
#include "../CMusashi.hpp"
#include "../Core/CTextureSlots.hpp"
#include "../Core/CustomCharacters.hpp"

#if JET2_MOD_CHARACTERS
// Small cache of custom BRC texture keys (0x60000000..0x67FFFFFF) that contain alpha-cutout
// transparency, so DrawSecondBufferScaled skips solid-black extruded outlines on cutout parts
// (e.g. VRoid fairy wings, lace hems, and cutout shoes) while keeping full outlines on opaque parts.
struct CutoutTexEntry {
	DWORD key;
	BYTE  cutout;
};
static CutoutTexEntry s_cutoutTexCache[512];

extern "C" void RegisterCustomTexCutout(DWORD texKey, const void * texRecordData, UINT recordSize) {
	if (texKey == 0 || texRecordData == NULL || recordSize < 36) return;
	const DWORD * hdr = (const DWORD *)texRecordData;
	DWORD dim = hdr[5];
	DWORD fmt = hdr[6];
	BYTE isCutout = 0;
	if (fmt == 6 && dim > 0 && dim <= 2048 && recordSize >= 32 + dim * dim * 4) {
		const BYTE * px = (const BYTE *)texRecordData + 32;
		UINT totalPx = dim * dim;
		UINT sampled = 0, trans = 0;
		for (UINT i = 0; i < totalPx; i += 16) {
			sampled++;
			if (px[i * 4 + 3] < 32) trans++;
		}
		if (sampled > 0 && trans * 100 >= sampled * 3) {
			isCutout = 1;
		}
	}
	UINT slot = (texKey * 2654435761u) & 511u;
	for (UINT probe = 0; probe < 16; probe++) {
		UINT idx = (slot + probe) & 511u;
		if (s_cutoutTexCache[idx].key == 0 || s_cutoutTexCache[idx].key == texKey) {
			s_cutoutTexCache[idx].key = texKey;
			s_cutoutTexCache[idx].cutout = isCutout;
			return;
		}
	}
	s_cutoutTexCache[slot].key = texKey;
	s_cutoutTexCache[slot].cutout = isCutout;
}

static BOOL IsCustomCutoutTexKey(DWORD texKey) {
	if (texKey == 0) return FALSE;
	UINT slot = (texKey * 2654435761u) & 511u;
	for (UINT probe = 0; probe < 16; probe++) {
		UINT idx = (slot + probe) & 511u;
		if (s_cutoutTexCache[idx].key == 0) return FALSE;
		if (s_cutoutTexCache[idx].key == texKey) return s_cutoutTexCache[idx].cutout != 0;
	}
	return FALSE;
}
#endif
#include "../Files/CXboxSaveManager.hpp"
#include "../../MUSASHI/CDrawFactory.hpp"
#include "../../MUSASHI/CMGameGL.hpp"
#define memcmp(a, b, n) HostSignatureCompare(a, b, n)   // host/files.cpp
extern "C" int __cdecl HostSignatureCompare(const void * a, const void * b, size_t bytes);

float __fastcall Cos(int x);
float FSqrt(float x);
UINT  getMissionFlags5Inverted();
void getSmthFromInactiveMssnStg(int animGroup);
void * AllocVirtual(DWORD size);
void   virtualFree(void * ptr);
void __stdcall ReleaseGLHandle(UINT handle);
void __stdcall FreeAligned16(void * block);
int __stdcall CreateGLHandle(void * material);
void * __stdcall AllocAligned16(UINT size);
BOOL IsMeshVisible(DWORD flags, ProgressMesh * mesh);
void __fastcall vProd(D3DVECTOR * out, D3DVECTOR * v, float a);
extern const DWORD g_materialTextureOps[]; // texture stage 1 operations by material blend
extern const DWORD g_materialBlendFactors[][2]; // blend factors by material blend
extern const DWORD g_materialAnimPeriods[]; // animation frame lengths by material blend
extern DWORD g_progressLayouts[]; // vertex formats by Progress::shaderIndex
void DrawAnimated(struct Progress * progress, struct ProgressMesh * meshes, struct Motion * anim, float time, int kind);
extern UINT g_objectCount;

extern BOOL g_fogEnable;
extern BOOL g_alphaBlendEnabled;
extern BOOL g_lighting;
extern int  g_texIndexPerStage[4];
extern DWORD g_textureOps[4];

// XAPI

extern FlareElement g_flareElements[10];

extern FlareSettings g_flareSettings[2];

extern D3DVECTOR g_sunPositions[5];

extern float g_lensFlareQuad[4][5];

extern D3DVECTOR g_squareCorners[4];

extern LightSettings g_defaultLightPart;

extern LightStack g_lightStack;

extern D3DVECTOR4 g_partLightAxisX;

extern D3DVECTOR4 g_partLightAxisDown;

extern char g_saveFileName[];

extern WCHAR g_jsrfSaveGameName[];

// Address: 0x00046A60
// Status: matching
// Reads the save file of the drive into lpvFileBuffer, skipping its
// signature. The third argument is not used.
BOOL CXboxSaveManager::CreateSave(char cDriveLetter, void * lpvFileBuffer, DWORD unused) {
	DWORD cbData = g_SaveData.GetSaveDataSize() * 3 + 0x4C;
	char  szDrive[] = "X:\\";
	char  szSaveDir[304];
	char  szPath[304];
	szDrive[0] = cDriveLetter;
	if (XCreateSaveGame(szDrive, g_jsrfSaveGameName, OPEN_EXISTING, 0, szSaveDir, 0x104) != ERROR_SUCCESS) {
		return FALSE;
	}
	wsprintf(szPath, "%s%s", szSaveDir, g_saveFileName);
	HANDLE hFile = CreateFile(szPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile != NULL) {
		BYTE  signature[20];
		DWORD dwRead;
		if (!ReadFile(hFile, signature, sizeof signature, &dwRead, NULL)) {
			CloseHandle(hFile);
		} else {
			BOOL bRead = ReadFile(hFile, lpvFileBuffer, cbData, &dwRead, NULL);
			CloseHandle(hFile);
			return bRead != FALSE;
		}
	}
	return FALSE;
}

// Address: 0x00046B60
// Status: matching
// Quality: stand-in (volatile, empty then-arm, see note)
// The high word of the free space is read and written back (test ecx, ecx; mov [esp+0x14], ecx; ja), which a 64-bit
// compare does not give: it uses a register zero and adds a jb. The volatile self-assignment stands in for whatever the
// original wrote; the empty then-arm keeps the esi push inside the block.
// Memory-unit blocks (16 KB) still needed for a save; only header 8 (the
// hard disk, drive U) is checked.
int CXboxSaveManager::GetBlocksNeeded(DWORD dwHeaderNo) {
	int  nBlocks = 0;
	char driveBuf1[] = "X:\\";
	if (dwHeaderNo == 8) {
		char driveBuf2[] = "X:\\";
		DWORD dwNeeded = g_SaveData.GetSaveDataSize() * 3 + 0x8060;
		ULARGE_INTEGER avail;
		ULARGE_INTEGER total;
		ULARGE_INTEGER totalFree;
		char savePathBuf[304];
		driveBuf2[0] = 'U';
		if (GetDiskFreeSpaceEx(driveBuf2, &avail, &total, &totalFree) && ((avail.u.HighPart = *(volatile DWORD *)&avail.u.HighPart) > 0 || avail.u.LowPart >= dwNeeded)) {
		} else {
			DWORD dwFreeBlocks = avail.u.LowPart >> 14;
			driveBuf1[0] = 'U';
			if (XCreateSaveGame(driveBuf1, g_jsrfSaveGameName, OPEN_EXISTING, 0, savePathBuf, 0x104) != ERROR_SUCCESS) {
				nBlocks = 5 - dwFreeBlocks;
			} else {
				nBlocks = 3 - dwFreeBlocks;
			}
		}
	}
	return nBlocks;
}

// Address: 0x00046C40
// Status: matching
// Checks the signature of the save file of the drive: 1 if it is valid, -1
// if the file is damaged, 0 if there is none. The second argument is not
// used.
// Spelling: early returns after the file is open, with the size test as two
// ifs (as one || condition the shared CloseHandle exit moves to the ReadFile
// test), the open file as an if around the rest (its return 0 is the last
// block), and memset for the computed signature (five dword stores; an = { 0 }
// initializer gives byte stores).
int CXboxSaveManager::SignFile(char cDriveLetter, char * unused) {
	char szDrive[] = "X:\\";
	char szSaveDir[304];
	char szPath[304];
	szDrive[0] = cDriveLetter;
	if (XCreateSaveGame(szDrive, g_jsrfSaveGameName, OPEN_EXISTING, 0, szSaveDir, 0x104) != ERROR_SUCCESS) {
		return 0;
	}
	wsprintf(szPath, "%s%s", szSaveDir, g_saveFileName);
	HANDLE hFile = CreateFile(szPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile != NULL) {
		DWORD cbData = g_SaveData.GetSaveDataSize() * 3 + 0x4C;
		DWORD dwSizeHigh;
		DWORD dwSize = GetFileSize(hFile, &dwSizeHigh);
		if (dwSizeHigh > 0) {
			CloseHandle(hFile);
			return -1;
		}
		if (dwSize != cbData + 0x14) {
			CloseHandle(hFile);
			return -1;
		}
		DWORD dwRead;
		BYTE  computed[20];
		BYTE  stored[20];
		memset(computed, 0, sizeof computed);
		if (!ReadFile(hFile, stored, sizeof stored, &dwRead, NULL)) {
			CloseHandle(hFile);
			return -1;
		}
		BYTE * lpData = (BYTE *)AllocVirtual(cbData);
		if (lpData == NULL) {
			CloseHandle(hFile);
			return -1;
		}
		if (!ReadFile(hFile, lpData, cbData, &dwRead, NULL)) {
			CloseHandle(hFile);
			virtualFree(lpData);
			return -1;
		}
		CloseHandle(hFile);
		HANDLE hCalcSig = XCalculateSignatureBegin(0);
		if (hCalcSig == INVALID_HANDLE_VALUE) {
			virtualFree(lpData);
			return -1;
		}
		if (XCalculateSignatureUpdate(hCalcSig, lpData, cbData) != ERROR_SUCCESS) {
			virtualFree(lpData);
			XCalculateSignatureEnd(hCalcSig, NULL);
			return -1;
		}
		XCalculateSignatureEnd(hCalcSig, (XCALCSIG_SIGNATURE *)computed);
		if (memcmp(computed, stored, sizeof computed) != 0) {
			virtualFree(lpData);
			return -1;
		}
		virtualFree(lpData);
		return 1;
	}
	return 0;
}

// Address: 0x00046E10
// Status: matching
int CXboxSaveManager::SignSave() {
	return SignFile('U', g_saveFileName);
}

// Address: 0x00046E20
// Status: matching
// Writes the signature and the save data; a failed write deletes the file.
// The third argument is not used.
// Spelling as SignFile: the open file as an if around the rest, memset for the
// signature, and the last test as two ifs (each jumps into a different earlier
// copy of the DeleteFile exit).
BOOL CXboxSaveManager::SaveGame(char cDriveLetter, void * lpvSaveData, DWORD unused) {
	DWORD cbData = g_SaveData.GetSaveDataSize() * 3 + 0x4C;
	char  szDrive[] = "X:\\";
	char  saveFilepath[304];
	char  saveDir[304];
	szDrive[0] = cDriveLetter;
	if (XCreateSaveGame(szDrive, g_jsrfSaveGameName, OPEN_ALWAYS, 0, saveDir, 0x104) != ERROR_SUCCESS) {
		return FALSE;
	}
	wsprintf(saveFilepath, "%s%s", saveDir, g_saveFileName);
	DeleteFile(saveFilepath);
	HANDLE hFile = CreateFile(saveFilepath, GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (hFile != NULL) {
		BYTE signature[20];
		memset(signature, 0, sizeof signature);
		HANDLE hCalcSig = XCalculateSignatureBegin(0);
		if (hCalcSig == INVALID_HANDLE_VALUE) {
			CloseHandle(hFile);
			return FALSE;
		}
		if (XCalculateSignatureUpdate(hCalcSig, (BYTE *)lpvSaveData, cbData) != ERROR_SUCCESS) {
			CloseHandle(hFile);
			XCalculateSignatureEnd(hCalcSig, NULL);
			return FALSE;
		}
		XCalculateSignatureEnd(hCalcSig, (XCALCSIG_SIGNATURE *)signature);
		DWORD dwWritten;
		if (!WriteFile(hFile, signature, sizeof signature, &dwWritten, NULL)) {
			CloseHandle(hFile);
			DeleteFile(saveFilepath);
			return FALSE;
		}
		if (dwWritten != sizeof signature) {
			CloseHandle(hFile);
			DeleteFile(saveFilepath);
			return FALSE;
		}
		BOOL bWritten = WriteFile(hFile, lpvSaveData, cbData, &dwWritten, NULL);
		CloseHandle(hFile);
		if (!bWritten) {
			DeleteFile(saveFilepath);
			return FALSE;
		}
		if (dwWritten != cbData) {
			DeleteFile(saveFilepath);
			return FALSE;
		}
		return TRUE;
	}
	return FALSE;
}

// Address: 0x00046FD0
// Status: matching
// Fills one header; only header 8 (the hard disk) is real. Always returns
// FALSE.
BOOL CXboxSaveManager::ReadSaveHeader(DWORD dwHeaderNo, SXboxSaveInfoHeader * buffer) {
	buffer->lastHeader     = FALSE;
	buffer->alsoLastHeader = FALSE;
	buffer->spaceAvailable = FALSE;
	buffer->signState      = 0;
	buffer->alwaysZero     = 0;
	if (dwHeaderNo == 8) {
		XGetDevices(&XDEVICE_TYPE_MEMORY_UNIT_TABLE);
		buffer->lastHeader     = TRUE;
		buffer->alsoLastHeader = TRUE;
		char  szDrive[] = "X:\\";
		DWORD dwNeeded = g_SaveData.GetSaveDataSize() * 3 + 0x8060;
		ULARGE_INTEGER avail;
		ULARGE_INTEGER total;
		ULARGE_INTEGER totalFree;
		szDrive[0] = 'U';
		if (GetDiskFreeSpaceEx(szDrive, &avail, &total, &totalFree) && (avail.u.HighPart > 0 || avail.u.LowPart >= dwNeeded)) {
			buffer->spaceAvailable = TRUE;
		}
		buffer->signState = SignFile('U', g_saveFileName);
	}
	return FALSE;
}

// Address: 0x00047080
// Status: matching
BOOL CXboxSaveManager::ReadSaveHeaders(SXboxSaveInfoHeader * buffer) {
	BOOL ret = FALSE;
	for (int i = 0; i < 9; i++, buffer++) {
		if (ReadSaveHeader(i, buffer) > 0) {
			ret = TRUE;
		}
	}
	return ret;
}

// Address: 0x000470C0
// Status: matching
BOOL CXboxSaveManager::CheckHeadersSigned(SXboxSaveInfoHeader * buffer) {
	SXboxSaveInfoHeader headers[9];
	if (buffer == NULL) {
		buffer = headers;
	}
	ReadSaveHeaders(buffer);
	for (int i = 0; i < 9; i++) {
		if (buffer[i].spaceAvailable || buffer[i].signState > 0) {
			return TRUE;
		}
	}
	return FALSE;
}

// Address: 0x00047110
// Status: matching
BOOL CXboxSaveManager::SaveDataExists(SXboxSaveInfoHeader * buffer) {
	SXboxSaveInfoHeader headers[9];
	if (buffer == NULL) {
		buffer = headers;
	}
	ReadSaveHeaders(buffer);
	for (int i = 0; i < 9; i++) {
		if (buffer[i].signState > 0) {
			return TRUE;
		}
	}
	return FALSE;
}

extern float g_secondBufferConstants[4];
extern void (Progress::* g_progressDrawFuncs[7])(Motion * anim, float frame);
extern void (Progress::* g_progressDrawAtFuncs[6])(Progress * other);

// Mesh functions called by Progress::DrawMeshes and DrawMeshesAt
extern void (* g_meshDrawFuncs[])(Progress * progress, ProgressMesh * mesh);

extern char * g_memoryUnitNamesJapanese[9];

extern char * g_memoryUnitNamesEnglish[9];

extern char * g_memoryUnitNamesFrench[9];

extern char * g_memoryUnitNamesGerman[9];

extern char * g_memoryUnitNamesSpanish[9];

extern char ** g_saveFileItemNames[5];

extern float g_colourShaderConstants[4];

extern D3DVECTOR4 g_partLightAxisX;

extern D3DVECTOR4 g_partLightAxisDown;

// Address: 0x001F9668
// Name of the save file in the save game directory
char g_saveFileName[] = "JSRFDATA.SAV";

// Address: 0x001F9678
// Name of the save game
WCHAR g_jsrfSaveGameName[] = L"JSRF Game Save Data";

// Address: 0x001F96A0
char * g_memoryUnitNamesJapanese[9] = {
	"\203\201\203\202\203\212\203\206\203j\203b\203g\202P\202`", "\203\201\203\202\203\212\203\206\203j\203b\203g\202P\202a", "\203\201\203\202\203\212\203\206\203j\203b\203g\202Q\202`", "\203\201\203\202\203\212\203\206\203j\203b\203g\202Q\202a", "\203\201\203\202\203\212\203\206\203j\203b\203g\202R\202`", "\203\201\203\202\203\212\203\206\203j\203b\203g\202R\202a", "\203\201\203\202\203\212\203\206\203j\203b\203g\202S\202`", "\203\201\203\202\203\212\203\206\203j\203b\203g\202S\202a",
	"\203n\201[\203h\203f\203B\203X\203N"
};

// Address: 0x001F96C4
char * g_memoryUnitNamesEnglish[9] = {
	"MEMORY UNIT 1A", "MEMORY UNIT 1B", "MEMORY UNIT 2A", "MEMORY UNIT 2B", "MEMORY UNIT 3A", "MEMORY UNIT 3B", "MEMORY UNIT 4A", "MEMORY UNIT 4B",
	"XBOX HARD DISK"
};

// Address: 0x001F96E8
char * g_memoryUnitNamesFrench[9] = {
	"CARTE MEMOIRE 1A", "CARTE MEMOIRE 1B", "CARTE MEMOIRE 2A", "CARTE MEMOIRE 2B", "CARTE MEMOIRE 3A", "CARTE MEMOIRE 3B", "CARTE MEMOIRE 4A", "CARTE MEMOIRE 4B",
	"DISQUE DUR XBOX"
};

// Address: 0x001F970C
char * g_memoryUnitNamesGerman[9] = {
	"MEMORY UNIT 1A", "MEMORY UNIT 1B", "MEMORY UNIT 2A", "MEMORY UNIT 2B", "MEMORY UNIT 3A", "MEMORY UNIT 3B", "MEMORY UNIT 4A", "MEMORY UNIT 4B",
	"XBOX-FESTPLATTE"
};

// Address: 0x001F9730
char * g_memoryUnitNamesSpanish[9] = {
	"  UM 1A", "  UM 1B", "  UM 2A", "  UM 2B", "  UM 3A", "  UM 3B", "  UM 4A", "  UM 4B",
	"disco de memoria"
};

extern char * g_memoryUnitNamesJapanese[9];
extern char * g_memoryUnitNamesEnglish[9];
extern char * g_memoryUnitNamesFrench[9];
extern char * g_memoryUnitNamesGerman[9];
extern char * g_memoryUnitNamesSpanish[9];
// Address: 0x001F9754
char ** g_saveFileItemNames[5] = { g_memoryUnitNamesJapanese, g_memoryUnitNamesEnglish, g_memoryUnitNamesFrench, g_memoryUnitNamesGerman, g_memoryUnitNamesSpanish };

// Address: 0x001F9768
int g_memoryUnitSlots_MAYBE[8][2] = { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 }, { 2, 0 }, { 2, 1 }, { 3, 0 }, { 3, 1 } };

// The texture keys of a Progress being created live in the scratch pad.
// Address: 0x00047160
// Status: matching
// Collects the distinct textures of the nodes with their keys in the scratch
// pad and keeps the keys. A node with textures but no parts has one.
void Progress::CollectTextures(ProgressNode * nodes, UINT count) {
	UINT keyCount = 0;
	for (UINT i = 0; i < count; i++) {
		PackedMaterial * texture = nodes[i].textures;
		UINT textureCount = nodes[i].textureCount;
		if (texture != NULL && nodes[i].partCount == 0) {
			textureCount = 1;
		}
		for (UINT j = 0; j < textureCount; j++) {
			UINT k;
			for (k = 0; k < keyCount; k++) {
				if (texture == ((ProgressTextureKey *)&g_scratchPad)[k].texture) {
					goto found;
				}
			}
			((ProgressTextureKey *)&g_scratchPad)[keyCount].texture = texture;
			((ProgressTextureKey *)&g_scratchPad)[keyCount].key = CreateGLHandle(texture);
			keyCount++;
		found:
			texture++;
		}
	}
	if (keyCount > 0) {
		this->textureKeys = new DWORD[keyCount];
		this->textureKeyCount = keyCount;
		ProgressTextureKey * key = (ProgressTextureKey *)&g_scratchPad;
		for (UINT i = 0; i < keyCount; i++, key++) {
			this->textureKeys[i] = key->key;
		}
	}
}

// Address: 0x00047230
// Status: matching
// Copies the parts of a node into its mesh with the texture keys collected by
// CollectTextures; a node without parts gets one covering the whole model.
void Progress::CopyParts(ProgressNode * node, ProgressMesh * mesh) {
	if (node->partCount == 0) {
		mesh->partCount = 1;
		mesh->parts = (ProgressMeshPart *)operator new(sizeof(ProgressMeshPart));
		mesh->parts->texture = -1;
		if (node->textures != NULL) {
			for (UINT i = 0; i < this->textureKeyCount; i++) {
				if (node->textures == ((ProgressTextureKey *)&g_scratchPad)[i].texture) {
					mesh->parts->texture = ((ProgressTextureKey *)&g_scratchPad)[i].key;
				}
			}
		}
		mesh->parts->partTextureIndex = node->partTextureIndex;
		MeshDescription * model = node->model;
		switch (model->primitiveKind) {
		case 0:
			mesh->parts->triangles = model->indexCount / 3;
			break;
		case 1:
			mesh->parts->triangles = model->indexCount - 2;
			break;
		case 2:
			mesh->parts->triangles = model->vertexCount >> 2;
			break;
		}
		mesh->parts->firstIndex = 0;
		mesh->parts->vertexStart_MAYBE = 0;
		mesh->parts->partSphere = NULL;
		return;
	}
	mesh->partCount = node->partCount;
	if (node->parts != NULL) {
		mesh->parts = (ProgressMeshPart *)operator new(node->partCount * sizeof(ProgressMeshPart));
		memcpy(mesh->parts, node->parts, node->partCount * sizeof(ProgressMeshPart));
		ProgressMeshPart * part = node->parts;
		for (UINT i = 0; i < node->partCount; i++, part++) {
			mesh->parts[i].texture = -1;
			if (node->textures != NULL) {
				PackedMaterial * texture = &node->textures[part->texture];
				for (UINT j = 0; j < this->textureKeyCount; j++) {
					if (texture == ((ProgressTextureKey *)&g_scratchPad)[j].texture) {
						mesh->parts[i].texture = ((ProgressTextureKey *)&g_scratchPad)[j].key;
					}
				}
			}
			if (part->partSphere != NULL) {
				D3DVECTOR4 * copy = (D3DVECTOR4 *)operator new(sizeof(D3DVECTOR4));
				mesh->parts[i].partSphere = copy;
				*copy = *(D3DVECTOR4 *)part->partSphere;
			}
		}
	} else {
		mesh->parts = NULL;
	}
}

// Address: 0x00047410
// Status: matching
// Creates the device buffer of a mesh and copies its parts. The first
// argument is unused. The call is written once per format: VC7 hoists the
// common pushes above the tests and merges the tails, as the original does;
// one call with a selected format (a ternary or helper) computes the format
// before pushing the other arguments.
void Progress::CreateMeshBuffer(CMGameGL * gl, ProgressNode * node, ProgressMesh * mesh, DWORD flags) {
	MeshDescription * model = node->model;
	if (this->flags & 2) {
		mesh->entry = this->entryList->MakeEntryFromMesh(g_progressLayouts[this->shaderIndex], model, flags);
	} else if (this->flags & 0x40) {
		mesh->entry = this->entryList->MakeEntryFromMesh(0x112, model, flags);
	} else {
		mesh->entry = this->entryList->MakeEntryFromMesh(model->flags, model, flags);
	}
	mesh->colouredEntry = 0;
	this->CopyParts(node, mesh);
}

// Address: 0x00047470
// Status: matching
void Progress::CreateWithSecondBuffer(CMGameGL * gl, CDrawFactory * source, ProgressNode * nodes) {
	this->flags |= 0x10;
	this->Create(gl, source, nodes);
}

// Address: 0x00047480
// Status: matching
// As CreateMeshBuffer, and also creates the second buffer, coloured from
// secondRed to secondAlpha (red, green, blue, alpha).
void Progress::CreateMeshBuffers(CMGameGL * gl, ProgressNode * node, ProgressMesh * mesh, DWORD flags) {
	MeshDescription * model = node->model;
	if (this->flags & 2) {
		mesh->entry = this->entryList->MakeEntryFromMesh(g_progressLayouts[this->shaderIndex], model, flags);
	} else if (this->flags & 0x40) {
		mesh->entry = this->entryList->MakeEntryFromMesh(0x112, model, flags);
	} else {
		mesh->entry = this->entryList->MakeEntryFromMesh(model->flags, model, flags);
	}
	this->CopyParts(node, mesh);
	D3DCOLOR colour = (((((DWORD)(this->secondAlpha * 255.0f) << 8) | (DWORD)(this->secondRed * 255.0f)) << 8
	                    | (DWORD)(this->secondGreen * 255.0f)) << 8) | (DWORD)(this->secondBlue * 255.0f);
	mesh->colouredEntry = this->entryList->MakeColouredEntry(colour, this->scale, model, flags);
}

// Address: 0x00047540
// Status: matching
void Progress::CreateSharedWithSecondBuffer(CMGameGL * gl, CBufferEntryList * device, ProgressNode * nodes) {
	this->flags |= 0x10;
	this->CreateShared(gl, device, nodes);
}

// Address: 0x00047550
// Status: matching
// Frees everything the object holds (slot 7; the destructor calls it). The
// device is released unless flag 0x100 says it is shared.
int Progress::Free() {
	if (this->textureKeys != NULL) {
		for (UINT i = 0; i < this->textureKeyCount; i++) {
			ReleaseGLHandle(this->textureKeys[i]);
		}
		delete this->textureKeys;
		this->textureKeys = NULL;
	}
	if (this->matrices != NULL) {
		FreeAligned16(this->matrices);
		this->matrices = NULL;
	}
	if (this->meshes != NULL) {
		this->FreeMesh(this->meshes);
		delete this->meshes;
		this->meshes = NULL;
	}
	if (this->secondMesh != NULL) {
		this->FreeMesh(this->secondMesh);
		delete this->secondMesh;
		this->secondMesh = NULL;
	}
	if (!(this->flags & 0x100) && this->entryList != NULL) {
		this->entryList->Release();
		this->entryList = NULL;
	}
	return 0;
}

// Address: 0x00047600
// Status: matching
// Frees the device buffers and parts of a mesh, then its two child meshes.
void Progress::FreeMesh(ProgressMesh * mesh) {
	if (mesh->entry != 0) {
		this->entryList->FreeEntry(mesh->entry);
	}
	if (mesh->colouredEntry != 0) {
		this->entryList->FreeEntry(mesh->colouredEntry);
	}
	if (mesh->parts != NULL) {
		ProgressMeshPart * part = mesh->parts;
		for (UINT i = 0; i < mesh->partCount; i++) {
			if (part->partSphere != NULL) {
				delete part->partSphere;
			}
			part++;
		}
		delete mesh->parts;
	}
	if (mesh->child != NULL) {
		this->FreeMesh(mesh->child);
	}
	if (mesh->sibling != NULL) {
		this->FreeMesh(mesh->sibling);
	}
}

// Address: 0x00047690
// Status: matching
// Slot 5: draws through the function of g_progressDrawFuncs for drawMode.
void Progress::Draw(Motion * anim, float frame) {
	if (this->entryList != NULL) {
		PushMatrix();
		(this->*g_progressDrawFuncs[this->drawMode])(anim, frame);
		PopMatrix();
	}
}

// Texture index of entry index of partTextures, or -1: GetPartTexture, also
// expanded in the draw functions.
inline int PartTexture(Progress * progress, UINT index) {
	if (progress->partTextures != NULL && index < progress->partTextures[0]) {
		return g_textureSlots.getTexIndex(progress->partTextures[index + 1]);
	}
	return -1;
}

// Address: 0x000476C0
// Status: matching
int Progress::GetPartTexture(UINT index) {
	return PartTexture(this, index);
}

// Address: 0x000476F0
// Status: matching
void Progress::DrawEntry(BufferEntry * entry) {
	this->entryList->DrawBufferEntry(entry);
}

// Address: 0x00047710
// Status: matching
void Progress::DrawEntryPrimitives(BufferEntry * entry, DWORD triangles, DWORD firstIndex) {
	this->entryList->DrawEntryRange(entry, triangles, firstIndex);
}

// Address: 0x00047730
// Status: matching
void Progress::DrawEntryQuads(BufferEntry * entry) {
	CVertexBuffer * buffer = this->entryList->GetEntryBuffer(entry, 0);
	g_pMGameGLInterface->setWorldTransform(0, (D3DMATRIX *)-1);
	buffer->SelectVertexShader();
	buffer->SetStreamSource(0);
	buffer->DrawBufferQuads();
}

// Address: 0x00047770
// Status: matching
void Progress::DrawEntryQuadList(BufferEntry * entry, DWORD count, DWORD firstIndex) {
	CVertexBuffer * buffer = this->entryList->GetEntryBuffer(entry, 0);
	g_pMGameGLInterface->setWorldTransform(0, (D3DMATRIX *)-1);
	buffer->SelectVertexShader();
	buffer->SetStreamSource(firstIndex);
	buffer->DrawQuadList(count);
}

// Address: 0x000477C0
// Status: matching
// Scale from the projection and the depth of a Progress's first matrix
// (callers pass this), at most 0.3.
void Progress::ProjectedScale(Progress * other) {
	float m[16];
	g_pMGameGLInterface->getTransform(1, (D3DMATRIX *)m, 0);
	this->scale = m[11] * other->matrices[0].m[14] * 0.0022f + 0.02f;
	if (this->scale > 0.3f) {
		this->scale = 0.3f;
	}
}

// Address: 0x00047820
// Status: matching
// Slot 6: draws through the function of g_progressDrawAtFuncs for drawMode, at the
// matrices of another Progress.
void Progress::DrawAt(Progress * other) {
	if (this->entryList != NULL) {
		PushMatrix();
		(this->*g_progressDrawAtFuncs[this->drawMode])(other);
		PopMatrix();
	}
}

// Address: 0x00047850
// Status: matching
// Draws the second buffer of secondMesh with the vertex shader context of
// shaderIndex, given every mesh matrix.
void Progress::DrawSecondBuffer() {
	CVertexShader * context = g_lpMusashi->progressScaledShaders[this->shaderIndex];
	if (context->SelectShader() >= 0) {
		context->SetShaderConstant(0, g_secondBufferConstants, 1);
		context->SetShaderConstant(7, NULL, 3);
		PushMatrix();
		for (UINT i = 0; i < this->matrixCount; i++) {
			LoadMatrix(this->matrices[i].m);
			context->SetShaderConstant(i * 4 + 11, NULL, 2);
		}
		PopMatrix();
		float values[4];
		values[0] = this->height;
		values[1] = this->scale;
		values[2] = 0.0f;
		values[3] = 0.0f;
		context->SetShaderConstant(2, values, 1);
		context->SetShaderConstant(1, &this->secondRed, 1);
		g_pMGameGLInterface->SetCullMode(2);
		(this->*drawEntry)(this->secondMesh->entry);
		g_objectCount++;
		g_pMGameGLInterface->SetCullMode(1);
		context->ClearShaderHandle();
	}
}

// Address: 0x00047970
// Status: matching
// With no argument, copies the current matrix into every mesh matrix.
void Progress::Animate(Motion * anim, float frame) {
	if (anim != 0) {
		DrawAnimated(this, this->meshes, anim, frame, 2);
		return;
	}
	StoreMatrix(this->matrices[0].m);
	for (UINT i = 1; i < this->matrixCount; i++) {
		this->matrices[i] = this->matrices[0];
	}
}

// Address: 0x000479D0
// Status: matching
// Calls the mesh function of g_meshDrawFuncs for each mesh that has a buffer.
void Progress::DrawMeshes(ProgressMesh * mesh, int function) {
	for (UINT i = 0; i < this->matrixCount; i++) {
		if (mesh->entry != 0) {
			g_meshDrawFuncs[function](this, mesh);
		}
		mesh++;
	}
}

// Address: 0x00047A10
// Status: matching
// Draws each mesh that has a second buffer at its matrix, raised by height,
// unlit and untextured. The translation row is copied as words (v4Copy): copied
// as floats, VC7 adds the height to the matrix element directly instead of
// reloading the copy. The mesh pointer steps before the counter.
void Progress::DrawFlat(ProgressMesh * meshes, ProgressMesh * secondMesh_MAYBE) {
	PushMatrix();
	if (g_lighting != FALSE) {
		g_lighting = FALSE;
		g_pMGameGLInterface->setLighting(FALSE);
	}
	if (g_texIndexPerStage[0] != -1) {
		g_texIndexPerStage[0] = -1;
		g_pMGameGLInterface->setTextureByIndex(0, -1);
	}
	g_pMGameGLInterface->SetCullMode(2);
	for (UINT i = 0; i < this->matrixCount; meshes++, i++) {
		if (meshes->colouredEntry != 0) {
			LoadMatrix(this->matrices[i].m);
			float t[4];
			v4Copy(t, &this->matrices[i].m[12]);
			t[2] += this->height;
			SetTranslate(t);
			this->entryList->DrawBufferEntry(meshes->colouredEntry);
			g_objectCount++;
		}
	}
	g_pMGameGLInterface->SetCullMode(1);
	PopMatrix();
}

// Address: 0x00047B10
// Status: matching
// Draws the second buffer of secondMesh with a vertex shader context, scaled
// by ProjectedScale (callers pass this as the first argument).
void Progress::DrawSecondBufferScaled(Progress * other, CVertexShader * context) {
	this->ProjectedScale(other);
	if (context->SelectShader() >= 0) {
		float values[4];
		values[0] = this->height;
		values[1] = this->scale;
		values[2] = 0.0f;
		values[3] = 0.0f;
		if (g_texIndexPerStage[0] != -1) {
			g_texIndexPerStage[0] = -1;
			g_pMGameGLInterface->setTextureByIndex(0, -1);
		}
		context->SetShaderConstant(2, values, 1);
		context->SetShaderConstant(1, &this->secondRed, 1);
		g_pMGameGLInterface->SetCullMode(2);
#if JET2_MOD_CHARACTERS
		BOOL hasCutoutPart = FALSE;
		if (this->partTextures != NULL && this->secondMesh != NULL && this->secondMesh->partCount > 0) {
			UINT ptCount = this->partTextures[0];
			for (UINT pi = 0; pi < this->secondMesh->partCount; pi++) {
				UINT tidx = this->secondMesh->parts[pi].partTextureIndex;
				if (tidx < ptCount && IsCustomCutoutTexKey(this->partTextures[1 + tidx])) {
					hasCutoutPart = TRUE;
					break;
				}
			}
		}
		if (hasCutoutPart) {
			UINT ptCount = this->partTextures[0];
			ProgressMeshPart * part = this->secondMesh->parts;
			for (UINT pi = 0; pi < this->secondMesh->partCount; pi++, part++) {
				UINT tidx = part->partTextureIndex;
				if (tidx < ptCount && IsCustomCutoutTexKey(this->partTextures[1 + tidx])) {
					continue;
				}
				this->entryList->DrawEntryRange(this->secondMesh->entry, part->triangles, part->firstIndex);
				g_objectCount++;
			}
		} else
#endif
		{
			this->entryList->DrawBufferEntry(this->secondMesh->entry);
			g_objectCount++;
		}
		g_pMGameGLInterface->SetCullMode(1);
		context->ClearShaderHandle();
	}
}

// Address: 0x00047BE0
// Status: matching
// As DrawMeshes over the meshes, each at its matrix.
void Progress::DrawMeshesAt(ProgressMatrix * matrices, int function) {
	ProgressMesh * mesh = this->meshes;
	for (UINT i = 0; i < this->matrixCount; i++, matrices++, mesh++) {
		if (mesh->entry != 0) {
			LoadMatrix(matrices->m);
			g_meshDrawFuncs[function](this, mesh);
		}
	}
}

// Address: 0x00047C30
// Status: matching
// As DrawFlat with the matrices given and the draw function at 0x64.
void Progress::DrawFlatAt(ProgressMatrix * matrices) {
	ProgressMesh * meshes = this->meshes;
	PushMatrix();
	if (g_lighting != FALSE) {
		g_lighting = FALSE;
		g_pMGameGLInterface->setLighting(FALSE);
	}
	if (g_texIndexPerStage[0] != -1) {
		g_texIndexPerStage[0] = -1;
		g_pMGameGLInterface->setTextureByIndex(0, -1);
	}
	if (g_texIndexPerStage[1] != -1) {
		g_texIndexPerStage[1] = -1;
		g_pMGameGLInterface->setTextureByIndex(1, -1);
	}
	g_pMGameGLInterface->SetCullMode(2);
	for (UINT i = 0; i < this->matrixCount; meshes++, i++) {
		if (meshes->colouredEntry != 0) {
			LoadMatrix(matrices[i].m);
			float t[4];
			v4Copy(t, &matrices[i].m[12]);
			t[2] += this->height;
			SetTranslate(t);
			(this->*drawEntry)(meshes->colouredEntry);
			g_objectCount++;
		}
	}
	g_pMGameGLInterface->SetCullMode(1);
	PopMatrix();
}

// Address: 0x00047D40
// Status: matching
// Builds the meshes of a node tree in preorder from *cursor, numbering them
// with *index, and leaves *cursor at the last mesh written.
void Progress::BuildTree(ProgressNode * node, ProgressMesh * * cursor, int * index) {
	ProgressMesh * mesh = *cursor;
	(*cursor)->nodeMatrix = node->matrix;
	(*cursor)->sphere = node->sphere;
	(*cursor)->matrix = *index;
	(*index)++;
	if (node->child != NULL) {
		mesh++;
		(*cursor)->child = mesh;
		this->BuildTree(node->child, &mesh, index);
	} else {
		(*cursor)->child = NULL;
	}
	if (node->sibling != NULL) {
		mesh++;
		(*cursor)->sibling = mesh;
		this->BuildTree(node->sibling, &mesh, index);
	} else {
		(*cursor)->sibling = NULL;
	}
	*cursor = mesh;
}

// The drawing kind (drawKind) and lighting flag from the model of the last
// node: ReadDrawKind, also expanded in Create and CreateShared. The
// 1/2 choice is an if/else: as a ternary the expanded copies hold the model
// and its flags in swapped registers (ReadDrawKind compiles the same either way).
inline void ReadLastModelKind(Progress * progress, ProgressNode * nodes, UINT count) {
	MeshDescription * model = nodes[count - 1].model;
	if (model != NULL) {
		if (model->flags & 0x1000) {
			if (model->flags & 8) {
				progress->drawKind = 1;
			} else {
				progress->drawKind = 2;
			}
		} else {
			progress->drawKind = (model->flags == 0x12) ? 3 : 0;
		}
		if (!(model->flags & 0x10)) {
			progress->flags &= ~1;
		}
	}
}

// Address: 0x00047E10
// Status: matching
void Progress::ReadDrawKind(ProgressNode * nodes, UINT count) {
	ReadLastModelKind(this, nodes, count);
}

// Address: 0x00047E60
// Status: matching
// Unlinks the last sibling of the first sibling list in the tree.
void Progress::UnlinkLastSibling(ProgressNode * node) {
	for (; node != NULL; node = node->child) {
		if (node->sibling != NULL) {
			for (; node != NULL; node = node->sibling) {
				if (node->sibling->sibling == NULL) {
					node->sibling = NULL;
					return;
				}
			}
			return;
		}
	}
}

// Address: 0x00047EA0
// Status: matching
// Counts the nodes of a tree and those with a model.
void Progress::CountNodes(ProgressNode * node, UINT * nodeCount, UINT * modelCount) {
	do {
		(*nodeCount)++;
		if (node->model != NULL) {
			(*modelCount)++;
		}
		if (node->child != NULL) {
			this->CountNodes(node->child, nodeCount, modelCount);
		}
		node = node->sibling;
	} while (node != NULL);
}

// Address: 0x00047EE0
// Status: matching
// Visibility test of the bounding sphere of secondMesh, or of the first mesh.
BOOL Progress::IsVisible() {
	ProgressMesh * mesh = this->secondMesh;
	if (mesh == NULL) {
		mesh = this->meshes;
	}
	D3DVECTOR4 sphere;
	sphere.x = mesh->sphere.x;
	sphere.y = mesh->sphere.y;
	sphere.z = mesh->sphere.z;
	sphere.w = mesh->sphere.w;
	SetTranslateTransformedCoord(mesh->nodeMatrix.m);
	TransformVertex(&sphere.x, &sphere.x);
	return g_pMGameGLInterface->SphereVisibility(&sphere);
}

// Address: 0x00047F40
// Status: matching
// Passes the textures of every part to CMGameGL slot 0x1B8 with a colour.
void Progress::SetPartColour(D3DCOLOR colour) {
	if (this->secondMesh != NULL) {
		for (UINT i = 0; i < this->secondMesh->partCount; i++) {
			g_pMGameGLInterface->SetMaterialPart(this->secondMesh->parts[i].texture, 1, colour);
		}
		return;
	}
	for (UINT i = 0; i < this->matrixCount; i++) {
		for (UINT j = 0; j < this->meshes[i].partCount; j++) {
			g_pMGameGLInterface->SetMaterialPart(this->meshes[i].parts[j].texture, 1, colour);
		}
	}
}

// Address: 0x00048000
// Status: matching
// Sets the constants of vertex shader context 4 of shaderIndex: a constant
// vector and every mesh matrix.
void Progress::SetShaderConstants() {
	float values[4];
	values[0] = 1024.0f;
	values[1] = 1.0f;
	values[2] = 0.0f;
	values[3] = 0.5f;
	CVertexShader * context = g_lpMusashi->progressShaders[this->shaderIndex][4];
	context->SetShaderConstant(0, values, 1);
	context->SetShaderConstant(6, NULL, 0x30);
	context->SetShaderConstant(7, NULL, 3);
	PushMatrix();
	for (UINT i = 0; i < this->matrixCount; i++) {
		LoadMatrix(this->matrices[i].m);
		context->SetShaderConstant(i * 4 + 11, NULL, 2);
	}
	PopMatrix();
}

// Address: 0x000480C0
// Status: matching
// Loads the matrix of a mesh and moves to its origin.
void Progress::LoadMeshMatrix(UINT index) {
	if (!(this->flags & 4) && index < this->matrixCount) {
		LoadMatrix(this->matrices[index].m);
		SetTranslateTransformedCoord(this->meshes[index].nodeMatrix.m);
	}
}

// Address: 0x00048100
// Status: matching
Progress::Progress() {
	this->drawMode = 0;
	this->shaderIndex = 0;
	this->entryList = NULL;
	this->meshes = NULL;
	this->secondMesh = NULL;
	this->matrices = NULL;
	this->flags = 9;
	this->secondRed = 0.08f;
	this->secondGreen = 0;
	this->secondBlue = 0;
	this->secondAlpha = 1.0f;
	this->scale = 0.08f;
	this->height = 0.0f;
	this->stage1Colour.w = 0.5f;
	this->stage1Colour.z = 0.5f;
	this->stage1Colour.y = 0.5f;
	this->stage1Colour.x = 0.5f;
	this->stage1Key = 0;
	this->stage1Operation = 1;
	this->alphaOverride = -1.0f;
	this->stage1AlphaOffset = 0;
	this->partTextures = NULL;
	this->drawEntry = &Progress::DrawEntry;
	this->drawEntryRange = &Progress::DrawEntryPrimitives;
	this->textureKeys = NULL;
	this->textureKeyCount = 0;
}

// Address: 0x00048180
// Status: matching
Progress::~Progress() {
	this->Free();
}

// Address: 0x00048190
// Status: matching
// Slot 1: creates the meshes from a node array, with a device from the
// source. Kinds 1 and 2 also build the last node's tree as secondMesh (kind 1
// with its own buffer, drawn by table 4).
void Progress::Create(CMGameGL * gl, CDrawFactory * source, ProgressNode * nodes) {
	UINT nodeCount = 0;
	UINT modelCount = 0;
	this->CountNodes(nodes, &nodeCount, &modelCount);
	this->CollectTextures(nodes, nodeCount);
	ReadLastModelKind(this, nodes, nodeCount);
	if (this->drawKind == 1 || this->drawKind == 2) {
		source->CreateEntryList(modelCount, 0, &this->entryList);
		this->secondMesh = new ProgressMesh;
		this->UnlinkLastSibling(nodes);
		nodeCount--;
		int index = 0;
		this->BuildTree(&nodes[nodeCount], &this->secondMesh, &index);
		if (this->drawKind == 1) {
			this->flags |= 2;
			this->CreateMeshBuffer(gl, &nodes[nodeCount], this->secondMesh, 0x100);
			this->drawMode = 4;
		}
	} else {
		if (this->flags & 0x10) {
			modelCount *= 2;
		}
		source->CreateEntryList(modelCount, 0, &this->entryList);
	}
	this->matrixCount = nodeCount;
	if (nodeCount > 0 && !(this->flags & 4)) {
		this->meshes = new ProgressMesh[nodeCount];
		this->matrices = (ProgressMatrix *)AllocAligned16(nodeCount * sizeof(ProgressMatrix));
		ProgressMesh * cursor = this->meshes;
		int index = 0;
		this->BuildTree(nodes, &cursor, &index);
		ProgressMesh * mesh = this->meshes;
		for (UINT i = 0; i < nodeCount; i++) {
			if (this->drawMode == 4 || nodes->model == NULL) {
				mesh->entry = 0;
				mesh->colouredEntry = 0;
				mesh->partCount = 0;
				mesh->parts = NULL;
			} else if (!(this->flags & 0x10)) {
				this->CreateMeshBuffer(gl, nodes, mesh, 0);
			} else {
				this->CreateMeshBuffers(gl, nodes, mesh, 0);
			}
			nodes++;
			mesh++;
		}
	}
	if (this->flags & 0x20) {
		this->drawEntry = &Progress::DrawEntryQuads;
		this->drawEntryRange = &Progress::DrawEntryQuadList;
	}
}

// Address: 0x00048390
// Status: matching
// Slot 3: as slot 1 with a device that is given and shared (flag 0x100).
void Progress::CreateShared(CMGameGL * gl, CBufferEntryList * device, ProgressNode * nodes) {
	UINT nodeCount = 0;
	UINT modelCount = 0;
	this->CountNodes(nodes, &nodeCount, &modelCount);
	this->CollectTextures(nodes, nodeCount);
	this->entryList = device;
	this->flags |= 0x100;
	ReadLastModelKind(this, nodes, nodeCount);
	if (this->drawKind == 1 || this->drawKind == 2) {
		this->secondMesh = new ProgressMesh;
		this->UnlinkLastSibling(nodes);
		nodeCount--;
		int index = 0;
		this->BuildTree(&nodes[nodeCount], &this->secondMesh, &index);
		if (this->drawKind == 1) {
			this->flags |= 2;
			this->CreateMeshBuffer(gl, &nodes[nodeCount], this->secondMesh, 0x100);
			this->drawMode = 4;
		}
	}
	this->matrixCount = nodeCount;
	if (nodeCount > 0 && !(this->flags & 4)) {
		this->meshes = new ProgressMesh[nodeCount];
		this->matrices = (ProgressMatrix *)AllocAligned16(nodeCount * sizeof(ProgressMatrix));
		ProgressMesh * cursor = this->meshes;
		int index = 0;
		this->BuildTree(nodes, &cursor, &index);
		ProgressMesh * mesh = this->meshes;
		for (UINT i = 0; i < nodeCount; i++) {
			if (this->drawMode == 4 || nodes->model == NULL) {
				mesh->entry = 0;
				mesh->colouredEntry = 0;
				mesh->partCount = 0;
				mesh->parts = NULL;
			} else if (!(this->flags & 0x10)) {
				this->CreateMeshBuffer(gl, nodes, mesh, 0);
			} else {
				this->CreateMeshBuffers(gl, nodes, mesh, 0);
			}
			nodes++;
			mesh++;
		}
	}
	if (this->flags & 0x20) {
		this->drawEntry = &Progress::DrawEntryQuads;
		this->drawEntryRange = &Progress::DrawEntryQuadList;
	}
}

// Address: 0x00048570
// Status: matching
// Draw table 0: lit by flag 1; unlit meshes with flag 0x40 go through the
// vertex shader context at CMusashi 0x520.
void Progress::DrawMode0(Motion * anim, float frame) {
	if (g_lighting != (this->flags & 1)) {
		g_lighting = this->flags & 1;
		g_pMGameGLInterface->setLighting(this->flags & 1);
	}
	if (!(this->flags & 1) && (this->flags & 0x40)) {
		CVertexShader * context = g_lpMusashi->plainShaders_MAYBE[0];
		if (context->SelectShader() >= 0) {
			context->SetShaderConstant(7, NULL, 3);
			if (anim == 0) {
				this->DrawMeshes(this->meshes, 5);
				this->Animate(0, 0);
			} else {
				DrawAnimated(this, this->meshes, anim, frame, 5);
			}
			context->ClearShaderHandle();
		}
	} else if (anim == 0) {
		this->DrawMeshes(this->meshes, 1);
		StoreMatrix(this->matrices[0].m);
		for (UINT i = 1; i < this->matrixCount; i++) {
			this->matrices[i] = this->matrices[0];
		}
	} else {
		DrawAnimated(this, this->meshes, anim, frame, 1);
	}
	if (this->flags & 0x10) {
		this->DrawFlat(this->meshes, this->secondMesh);
	}
}

// Address: 0x00048690
// Status: matching
// Draw table 1: unlit, texture stage 1 from stage1Key with the operation
// stage1Operation and constant colour stage1Colour (alpha raised by stage1AlphaOffset), through
// the device or, with flag 0x40, the vertex shader context at CMusashi 0x530.
// The colour is copied as words with v4Copy (as in the other draw functions): copied
// as floats, VC7 adds stage1AlphaOffset to stage1Colour.w directly instead of to the copy.
void Progress::DrawMode1(Motion * anim, float frame) {
	if (g_lighting != FALSE) {
		g_lighting = FALSE;
		g_pMGameGLInterface->setLighting(FALSE);
	}
	if (g_textureOps[1] != this->stage1Operation) {
		g_textureOps[1] = this->stage1Operation;
		g_pMGameGLInterface->setTextureOps(1, this->stage1Operation);
	}
	if (g_texIndexPerStage[1] != g_textureSlots.getTexIndex(this->stage1Key)) {
		g_texIndexPerStage[1] = g_textureSlots.getTexIndex(this->stage1Key);
		g_pMGameGLInterface->setTextureByIndex(1, g_textureSlots.getTexIndex(this->stage1Key));
	}
	g_pMGameGLInterface->SetAddressMode(1, FALSE);
	float colour[4];
	v4Copy(colour, &this->stage1Colour);
	colour[3] += this->stage1AlphaOffset;
	if (!(this->flags & 0x40)) {
		if (this->entryList->SetTextureTransformKind(1, 4) >= 0) {
			this->entryList->SetTextureTransform(1, colour);
			if (anim == 0) {
				this->DrawMeshes(this->meshes, 0);
				this->Animate(0, 0);
			} else {
				DrawAnimated(this, this->meshes, anim, frame, 0);
			}
			this->entryList->ResetTextureTransform(1);
			g_pMGameGLInterface->setTexCoordIndex(1, 1);
		}
	} else {
		CVertexShader * context = g_lpMusashi->plainShaders_MAYBE[4];
		if (context->SelectShader() >= 0) {
			context->SetShaderConstant(2, colour, 1);
			context->SetShaderConstant(6, NULL, 0x30);
			context->SetShaderConstant(7, NULL, 3);
			if (anim == 0) {
				this->DrawMeshes(this->meshes, 5);
				this->Animate(0, 0);
			} else {
				DrawAnimated(this, this->meshes, anim, frame, 5);
			}
			context->ClearShaderHandle();
		}
	}
	g_pMGameGLInterface->SetAddressMode(1, TRUE);
	if (g_texIndexPerStage[1] != -1) {
		g_texIndexPerStage[1] = -1;
		g_pMGameGLInterface->setTextureByIndex(1, -1);
	}
	if (this->flags & 0x10) {
		this->DrawFlat(this->meshes, this->secondMesh);
	}
}

// Address: 0x000488B0
// Status: matching
// Draw table 2: unlit, mesh function 3, or 6 with flag 0x40.
void Progress::DrawMode2(Motion * anim, float frame) {
	if (g_lighting != FALSE) {
		g_lighting = FALSE;
		g_pMGameGLInterface->setLighting(FALSE);
	}
	if (!(this->flags & 0x40)) {
		if (anim == 0) {
			this->DrawMeshes(this->meshes, 3);
			StoreMatrix(this->matrices[0].m);
			for (UINT i = 1; i < this->matrixCount; i++) {
				this->matrices[i] = this->matrices[0];
			}
		} else {
			DrawAnimated(this, this->meshes, anim, frame, 3);
		}
	} else if (anim == 0) {
		this->DrawMeshes(this->meshes, 6);
		StoreMatrix(this->matrices[0].m);
		for (UINT i = 1; i < this->matrixCount; i++) {
			this->matrices[i] = this->matrices[0];
		}
	} else {
		DrawAnimated(this, this->meshes, anim, frame, 6);
	}
	g_pMGameGLInterface->setTexCoordIndex(1, 1);
	if (g_texIndexPerStage[1] != -1) {
		g_texIndexPerStage[1] = -1;
		g_pMGameGLInterface->setTextureByIndex(1, -1);
	}
	if (this->flags & 0x10) {
		this->DrawFlat(this->meshes, this->secondMesh);
	}
}

// Address: 0x000489E0
// Status: matching
// Draw table 3 and 4: through a vertex shader context of shaderIndex (4 with
// texture stage 1 for kind 4, else 8 when lit, else 0), each part of
// secondMesh with its material colour and texture.
void Progress::DrawMode3(Motion * anim, float frame) {
	if (g_lighting != FALSE) {
		g_lighting = FALSE;
		g_pMGameGLInterface->setLighting(FALSE);
	}
	this->Animate(anim, frame);
	LoadMatrix(this->matrices[0].m);
	if (IsMeshVisible(this->flags, this->secondMesh)) {
		CVertexShader ** contexts = g_lpMusashi->progressShaders[this->shaderIndex];
		CVertexShader * context;
		if (this->drawMode == 4) {
			context = contexts[4];
			g_pMGameGLInterface->SetAddressMode(1, FALSE);
			if (g_textureOps[1] != this->stage1Operation) {
				g_textureOps[1] = this->stage1Operation;
				g_pMGameGLInterface->setTextureOps(1, this->stage1Operation);
			}
			if (g_texIndexPerStage[1] != g_textureSlots.getTexIndex(this->stage1Key)) {
				g_texIndexPerStage[1] = g_textureSlots.getTexIndex(this->stage1Key);
				g_pMGameGLInterface->setTextureByIndex(1, g_textureSlots.getTexIndex(this->stage1Key));
			}
		} else if (this->flags & 1) {
			context = contexts[8];
		} else {
			context = contexts[0];
		}
		if (context->SelectShader() >= 0) {
			float colour[4];
			v4Copy(colour, &this->stage1Colour);
			colour[3] += this->stage1AlphaOffset;
			context->SetShaderConstant(0, g_colourShaderConstants, 1);
			context->SetShaderConstant(2, colour, 1);
			context->SetShaderConstant(6, NULL, 0x30);
			context->SetShaderConstant(7, NULL, 3);
			PushMatrix();
			for (UINT i = 0; i < this->matrixCount; i++) {
				LoadMatrix(this->matrices[i].m);
				context->SetShaderConstant(i * 4 + 11, NULL, 2);
			}
			PopMatrix();
			ProgressMeshPart * part = this->secondMesh->parts;
			for (UINT j = 0; j < this->secondMesh->partCount; j++) {
				DWORD material;
				g_pMGameGLInterface->GetMaterialPart(part->texture, 1, &material);
				float diffuse[4];
				diffuse[0] = (float)((material >> 16) & 0xFF) * (1.0f / 255.0f);
				diffuse[1] = (float)((material >> 8) & 0xFF) * (1.0f / 255.0f);
				diffuse[2] = (float)(material & 0xFF) * (1.0f / 255.0f);
				diffuse[3] = (float)(material >> 24) * (1.0f / 255.0f);
				if (this->alphaOverride >= 0.0f) {
					diffuse[3] = this->alphaOverride;
				}
				context->SetShaderConstant(1, diffuse, 1);
				if (g_texIndexPerStage[0] != PartTexture(this, part->partTextureIndex)) {
					g_texIndexPerStage[0] = PartTexture(this, part->partTextureIndex);
					g_pMGameGLInterface->setTextureByIndex(0, PartTexture(this, part->partTextureIndex));
				}
				(this->*drawEntryRange)(this->secondMesh->entry, part->triangles, part->firstIndex);
				g_objectCount++;
				part++;
			}
			context->ClearShaderHandle();
		}
		if (this->drawMode == 4) {
			g_pMGameGLInterface->SetAddressMode(1, TRUE);
			if (g_texIndexPerStage[1] != -1) {
				g_texIndexPerStage[1] = -1;
				g_pMGameGLInterface->setTextureByIndex(1, -1);
			}
		}
		if (this->flags & 0x10) {
			this->DrawSecondBufferScaled(this, g_lpMusashi->progressScaledShaders[this->shaderIndex]);
		}
	}
}

// Address: 0x00048DB0
// Status: matching
// Draw table 5: each part of secondMesh through a vertex shader context of
// shaderIndex picked by its material (CMGameGL slot 0x1BC): the low nibble of
// byte 6 selects the pass (0 blended, 1-4 and 5 with texture stage 1, 6
// projected through the CMusashi vectors 0x578 and 0x588, 7 animated), the
// high nibble the blend and texture operation tables. The mode is reduced to
// the pass except for 7 and 15 (scroll in u or v), and a mode of 0 restores
// the blend afterwards. The matrix constants are set once, through the first
// context that begins.
// Source shapes that the bytes need (shared with DrawAtMode5): stage1 is
// cleared before the material byte is split, the texture coordinates are an
// aggregate initializer (zero-filled through a register), the two projected
// axes are one array, and part is formed before the context row.
void Progress::DrawMode5(Motion * anim, float frame) {
	UINT i;
	BOOL fogEnable = g_fogEnable;
	if (g_lighting != FALSE) {
		g_lighting = FALSE;
		g_pMGameGLInterface->setLighting(FALSE);
	}
	this->Animate(anim, frame);
	LoadMatrix(this->matrices[0].m);
	if (IsMeshVisible(this->flags, this->secondMesh)) {
		BOOL constantsSet = FALSE;
		ProgressMeshPart * part = this->secondMesh->parts;
		CVertexShader ** contexts = g_lpMusashi->progressShaders[this->shaderIndex];
		for (i = 0; i < this->secondMesh->partCount; i++, part++) {
			DWORD material[5];
			g_pMGameGLInterface->GetMaterialPart(part->texture, 0x20, material);
			BOOL stage1 = FALSE;
			UINT bits = (material[1] >> 16) & 0xFF;
			UINT mode = bits & 0xF;
			UINT blend = bits >> 4 & 0xF;
			float uv[8] = {
				(float)((material[1] >> 8) & 0xF) * (1.0f / 16.0f),
				(float)((material[1] >> 12) & 0xF) * (1.0f / 16.0f),
				(float)(material[1] & 0xF) * (1.0f / 16.0f),
				(float)((material[1] >> 4) & 0xF) * (1.0f / 16.0f),
			};
			float diffuse[4];
			diffuse[0] = (float)((material[0] >> 16) & 0xFF) * (1.0f / 255.0f);
			diffuse[1] = (float)((material[0] >> 8) & 0xFF) * (1.0f / 255.0f);
			diffuse[2] = (float)(material[0] & 0xFF) * (1.0f / 255.0f);
			diffuse[3] = (float)(material[0] >> 24) * (1.0f / 255.0f);
			if (this->alphaOverride >= 0.0f) {
				diffuse[3] = this->alphaOverride;
			}
			if (g_texIndexPerStage[0] != PartTexture(this, part->partTextureIndex)) {
				g_texIndexPerStage[0] = PartTexture(this, part->partTextureIndex);
				g_pMGameGLInterface->setTextureByIndex(0, PartTexture(this, part->partTextureIndex));
			}
			CVertexShader * context;
			material[1] &= 0xFFFFFF;
			if (material[1] == 0xFFFFFF || material[1] == 0xFF0000) {
				if (g_texIndexPerStage[1] != -1) {
					g_texIndexPerStage[1] = -1;
					g_pMGameGLInterface->setTextureByIndex(1, -1);
				}
				context = contexts[8];
			} else {
				switch (mode & 7) {
				case 7: {
					UINT period = g_materialAnimPeriods[blend];
					UINT frame = g_lpActMan->m_dwAnimStep_MAYBE % (((material[1] & 0xFF) + 1) * period) / period;
					float step = (float)((material[1] >> 8) & 0xFF) * (1.0f / 256.0f);
					uv[3] = 1.0f;
					uv[0] = 1.0f;
					uv[2] = 0.0f;
					uv[1] = 0.0f;
					if (mode == 7) {
						uv[4] = (float)frame * step;
						uv[5] = 0.0f;
					} else {
						uv[4] = 0.0f;
						uv[5] = (float)frame * step;
					}
					context = contexts[7];
					if (g_texIndexPerStage[1] != -1) {
						g_texIndexPerStage[1] = -1;
						g_pMGameGLInterface->setTextureByIndex(1, -1);
					}
					break;
				}
				case 4:
					uv[3] += this->stage1AlphaOffset;
					g_pMGameGLInterface->SetAddressMode(1, FALSE);
					stage1 = TRUE;
				case 1:
				case 2:
				case 3:
					mode &= 7;
					if (g_textureOps[1] != g_materialTextureOps[blend]) {
						g_textureOps[1] = g_materialTextureOps[blend];
						g_pMGameGLInterface->setTextureOps(1, g_materialTextureOps[blend]);
					}
					if (g_texIndexPerStage[1] != g_textureSlots.getTexIndex(this->stage1Key)) {
						g_texIndexPerStage[1] = g_textureSlots.getTexIndex(this->stage1Key);
						g_pMGameGLInterface->setTextureByIndex(1, g_textureSlots.getTexIndex(this->stage1Key));
					}
					context = contexts[mode];
					break;
				case 5:
					mode = 5;
					if (g_textureOps[1] != g_materialTextureOps[blend]) {
						g_textureOps[1] = g_materialTextureOps[blend];
						g_pMGameGLInterface->setTextureOps(1, g_materialTextureOps[blend]);
					}
					if (g_texIndexPerStage[1] != g_textureSlots.getTexIndex(this->stage1Key)) {
						g_texIndexPerStage[1] = g_textureSlots.getTexIndex(this->stage1Key);
						g_pMGameGLInterface->setTextureByIndex(1, g_textureSlots.getTexIndex(this->stage1Key));
					}
					context = contexts[5];
					context->SetShaderConstant(3, NULL, 0x40);
					break;
				case 6: {
					D3DVECTOR4 axes[2];
					vProd((D3DVECTOR *)&axes[0], (D3DVECTOR *)&g_lpMusashi->billboardAxisA_MAYBE, uv[0]);
					vProd((D3DVECTOR *)&axes[1], (D3DVECTOR *)&g_lpMusashi->billboardAxisB_MAYBE, uv[2]);
					axes[0].w = uv[1];
					axes[1].w = uv[3];
					uv[0] = axes[0].x;
					uv[1] = axes[1].x;
					uv[2] = axes[0].y;
					uv[3] = axes[1].y;
					uv[4] = axes[0].z;
					uv[5] = axes[1].z;
					uv[6] = axes[0].w;
					uv[7] = axes[1].w;
					context = contexts[6];
					g_pMGameGLInterface->SetAddressMode(1, FALSE);
					stage1 = TRUE;
					if (g_textureOps[1] != g_materialTextureOps[blend]) {
						g_textureOps[1] = g_materialTextureOps[blend];
						g_pMGameGLInterface->setTextureOps(1, g_materialTextureOps[blend]);
					}
					if (g_texIndexPerStage[1] != g_textureSlots.getTexIndex(this->stage1Key)) {
						g_texIndexPerStage[1] = g_textureSlots.getTexIndex(this->stage1Key);
						g_pMGameGLInterface->setTextureByIndex(1, g_textureSlots.getTexIndex(this->stage1Key));
					}
					mode = 6;
					break;
				}
				case 0:
					mode = 0;
					if (g_texIndexPerStage[1] != -1) {
						g_texIndexPerStage[1] = -1;
						g_pMGameGLInterface->setTextureByIndex(1, -1);
					}
					if (blend > 0) {
						g_pMGameGLInterface->SetBlendFunc(g_materialBlendFactors[blend][0], g_materialBlendFactors[blend][1]);
						if ((blend == 2 || blend == 5) && g_fogEnable != FALSE) {
							g_fogEnable = FALSE;
							g_pMGameGLInterface->setFogEnable(FALSE);
						}
					}
					context = contexts[0];
					break;
				}
			}
			if (context->SelectShader() >= 0) {
				if (!constantsSet) {
					float constants[4];
					constants[0] = 1024.0f;
					constants[1] = 1.0f;
					constants[2] = 0.0f;
					constants[3] = 0.5f;
					context->SetShaderConstant(0, constants, 1);
					context->SetShaderConstant(6, NULL, 0x30);
					context->SetShaderConstant(7, NULL, 3);
					PushMatrix();
					for (UINT j = 0; j < this->matrixCount; j++) {
						LoadMatrix(this->matrices[j].m);
						context->SetShaderConstant(j * 4 + 11, NULL, 2);
					}
					PopMatrix();
					constantsSet = TRUE;
				}
				context->SetShaderConstant(1, diffuse, 1);
				context->SetShaderConstant(2, uv, 2);
				this->entryList->DrawEntryRange(this->secondMesh->entry, part->triangles, part->firstIndex);
				g_objectCount++;
				if (mode == 0 && blend > 0) {
					g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
					if ((blend == 2 || blend == 5) && g_fogEnable != fogEnable) {
						g_fogEnable = fogEnable;
						g_pMGameGLInterface->setFogEnable(fogEnable);
					}
				}
				context->ClearShaderHandle();
			}
			if (stage1) {
				g_pMGameGLInterface->SetAddressMode(1, TRUE);
			}
		}
		if (g_texIndexPerStage[1] != -1) {
			g_texIndexPerStage[1] = -1;
			g_pMGameGLInterface->setTextureByIndex(1, -1);
		}
		if (this->flags & 0x10) {
			this->DrawSecondBufferScaled(this, g_lpMusashi->progressScaledShaders[this->shaderIndex]);
		}
	}
}

// Address: 0x000496E0
// Status: matching
// Draw table 6: unlit, texture stage 1 from stage1Key with operation 2, mesh
// function 4.
void Progress::DrawMode6(Motion * anim, float frame) {
	if (g_lighting != FALSE) {
		g_lighting = FALSE;
		g_pMGameGLInterface->setLighting(FALSE);
	}
	if (g_textureOps[1] != 2) {
		g_textureOps[1] = 2;
		g_pMGameGLInterface->setTextureOps(1, 2);
	}
	if (g_texIndexPerStage[1] != g_textureSlots.getTexIndex(this->stage1Key)) {
		g_texIndexPerStage[1] = g_textureSlots.getTexIndex(this->stage1Key);
		g_pMGameGLInterface->setTextureByIndex(1, g_textureSlots.getTexIndex(this->stage1Key));
	}
	g_pMGameGLInterface->SetAddressMode(1, FALSE);
	this->DrawMeshes(this->meshes, 4);
	g_pMGameGLInterface->SetAddressMode(1, TRUE);
	if (g_texIndexPerStage[1] != -1) {
		g_texIndexPerStage[1] = -1;
		g_pMGameGLInterface->setTextureByIndex(1, -1);
	}
}

// Address: 0x000497E0
// Status: matching
// Draw table 2 entry 0: as table 1 entry 0 (DrawMode0) at the matrices of
// another Progress, always lit.
void Progress::DrawAtMode0(Progress * other) {
	if (g_lighting != TRUE) {
		g_lighting = TRUE;
		g_pMGameGLInterface->setLighting(TRUE);
	}
	if (!(this->flags & 0x40)) {
		this->DrawMeshesAt(other->matrices, 1);
	} else {
		CVertexShader * context = g_lpMusashi->plainShaders_MAYBE[0];
		if (context->SelectShader() >= 0) {
			context->SetShaderConstant(5, NULL, 3);
			this->DrawMeshesAt(other->matrices, 5);
			StoreMatrix(this->matrices[0].m);
			for (UINT i = 1; i < this->matrixCount; i++) {
				this->matrices[i] = this->matrices[0];
			}
			context->ClearShaderHandle();
		}
	}
	if (this->flags & 0x10) {
		this->DrawFlatAt(other->matrices);
	}
}

// Address: 0x000498B0
// Status: matching
// Draw table 2 entry 1: as DrawMode1 at the matrices of another Progress
// (vertex shader context at CMusashi 0x524).
void Progress::DrawAtMode1(Progress * other) {
	if (g_lighting != FALSE) {
		g_lighting = FALSE;
		g_pMGameGLInterface->setLighting(FALSE);
	}
	if (g_textureOps[1] != this->stage1Operation) {
		g_textureOps[1] = this->stage1Operation;
		g_pMGameGLInterface->setTextureOps(1, this->stage1Operation);
	}
	if (g_texIndexPerStage[1] != g_textureSlots.getTexIndex(this->stage1Key)) {
		g_texIndexPerStage[1] = g_textureSlots.getTexIndex(this->stage1Key);
		g_pMGameGLInterface->setTextureByIndex(1, g_textureSlots.getTexIndex(this->stage1Key));
	}
	g_pMGameGLInterface->SetAddressMode(1, FALSE);
	float colour[4];
	v4Copy(colour, &this->stage1Colour);
	colour[3] += this->stage1AlphaOffset;
	if (!(this->flags & 0x40)) {
		if (this->entryList->SetTextureTransformKind(1, 4) >= 0) {
			this->entryList->SetTextureTransform(1, colour);
			this->DrawMeshesAt(other->matrices, 0);
			this->entryList->ResetTextureTransform(1);
			g_pMGameGLInterface->setTexCoordIndex(1, 1);
		}
	} else {
		CVertexShader * context = g_lpMusashi->plainShaders_MAYBE[1];
		if (context->SelectShader() >= 0) {
			context->SetShaderConstant(5, NULL, 3);
			context->SetShaderConstant(9, colour, 1);
			context->SetShaderConstant(10, NULL, 0x30);
			this->DrawMeshesAt(other->matrices, 5);
			context->ClearShaderHandle();
		}
	}
	g_pMGameGLInterface->SetAddressMode(1, TRUE);
	if (g_texIndexPerStage[1] != -1) {
		g_texIndexPerStage[1] = -1;
		g_pMGameGLInterface->setTextureByIndex(1, -1);
	}
	if (this->flags & 0x10) {
		this->DrawFlatAt(other->matrices);
	}
}

// Address: 0x00049A80
// Status: matching
// Draw table 2 entry 2: unlit, mesh function 3 at the matrices of another
// Progress.
void Progress::DrawAtMode2(Progress * other) {
	if (g_lighting != FALSE) {
		g_lighting = FALSE;
		g_pMGameGLInterface->setLighting(FALSE);
	}
	this->DrawMeshesAt(other->matrices, 3);
	if (this->flags & 0x10) {
		this->DrawFlatAt(other->matrices);
	}
	g_pMGameGLInterface->setTexCoordIndex(0, 0);
	g_pMGameGLInterface->setTexCoordIndex(1, 1);
	if (g_texIndexPerStage[1] != -1) {
		g_texIndexPerStage[1] = -1;
		g_pMGameGLInterface->setTextureByIndex(1, -1);
	}
}

// Address: 0x00049B20
// Status: matching
// Draw table 2 entries 3 and 4: as DrawMode3 at the matrix of another
// Progress, without the matrix constants.
void Progress::DrawAtMode3(Progress * other) {
	if (g_lighting != FALSE) {
		g_lighting = FALSE;
		g_pMGameGLInterface->setLighting(FALSE);
	}
	LoadMatrix(other->matrices[0].m);
	if (IsMeshVisible(this->flags, this->secondMesh)) {
		CVertexShader ** contexts = g_lpMusashi->progressShaders[this->shaderIndex];
		CVertexShader * context;
		if (this->drawMode == 4) {
			context = contexts[4];
			g_pMGameGLInterface->SetAddressMode(1, FALSE);
			if (g_textureOps[1] != this->stage1Operation) {
				g_textureOps[1] = this->stage1Operation;
				g_pMGameGLInterface->setTextureOps(1, this->stage1Operation);
			}
			if (g_texIndexPerStage[1] != g_textureSlots.getTexIndex(this->stage1Key)) {
				g_texIndexPerStage[1] = g_textureSlots.getTexIndex(this->stage1Key);
				g_pMGameGLInterface->setTextureByIndex(1, g_textureSlots.getTexIndex(this->stage1Key));
			}
		} else if (this->flags & 1) {
			context = contexts[8];
		} else {
			context = contexts[0];
		}
		if (context->SelectShader() >= 0) {
			ProgressMeshPart * part = this->secondMesh->parts;
			float colour[4];
			v4Copy(colour, &this->stage1Colour);
			colour[3] += this->stage1AlphaOffset;
			context->SetShaderConstant(2, colour, 1);
			for (UINT j = 0; j < this->secondMesh->partCount; j++) {
				DWORD material;
				g_pMGameGLInterface->GetMaterialPart(part->texture, 1, &material);
				float diffuse[4];
				diffuse[0] = (float)((material >> 16) & 0xFF) * (1.0f / 255.0f);
				diffuse[1] = (float)((material >> 8) & 0xFF) * (1.0f / 255.0f);
				diffuse[2] = (float)(material & 0xFF) * (1.0f / 255.0f);
				diffuse[3] = (float)(material >> 24) * (1.0f / 255.0f);
				if (this->alphaOverride >= 0.0f) {
					diffuse[3] = this->alphaOverride;
				}
				context->SetShaderConstant(1, diffuse, 1);
				if (g_texIndexPerStage[0] != PartTexture(this, part->partTextureIndex)) {
					g_texIndexPerStage[0] = PartTexture(this, part->partTextureIndex);
					g_pMGameGLInterface->setTextureByIndex(0, PartTexture(this, part->partTextureIndex));
				}
				(this->*drawEntryRange)(this->secondMesh->entry, part->triangles, part->firstIndex);
				g_objectCount++;
				part++;
			}
			context->ClearShaderHandle();
		}
		if (this->drawMode == 4) {
			g_pMGameGLInterface->SetAddressMode(1, TRUE);
			if (g_texIndexPerStage[1] != -1) {
				g_texIndexPerStage[1] = -1;
				g_pMGameGLInterface->setTextureByIndex(1, -1);
			}
		}
		if (this->flags & 0x10) {
			this->DrawSecondBufferScaled(other, g_lpMusashi->progressScaledShaders[this->shaderIndex]);
		}
	}
}

// Address: 0x00049E80
// Status: matching
// Draw table 2 entry 5: as DrawMode5 at the matrix of another Progress,
// without the matrix constants. The body runs to 0x0004A694.
void Progress::DrawAtMode5(Progress * other) {
	UINT i;
	BOOL fogEnable = g_fogEnable;
	if (g_lighting != FALSE) {
		g_lighting = FALSE;
		g_pMGameGLInterface->setLighting(FALSE);
	}
	LoadMatrix(other->matrices[0].m);
	if (IsMeshVisible(this->flags, this->secondMesh)) {
		ProgressMeshPart * part = this->secondMesh->parts;
		CVertexShader ** contexts = g_lpMusashi->progressShaders[this->shaderIndex];
		for (i = 0; i < this->secondMesh->partCount; i++, part++) {
			DWORD material[5];
			g_pMGameGLInterface->GetMaterialPart(part->texture, 0x20, material);
			BOOL stage1 = FALSE;
			UINT bits = (material[1] >> 16) & 0xFF;
			UINT mode = bits & 0xF;
			UINT blend = bits >> 4 & 0xF;
			float uv[8] = {
				(float)((material[1] >> 8) & 0xF) * (1.0f / 16.0f),
				(float)((material[1] >> 12) & 0xF) * (1.0f / 16.0f),
				(float)(material[1] & 0xF) * (1.0f / 16.0f),
				(float)((material[1] >> 4) & 0xF) * (1.0f / 16.0f),
			};
			float diffuse[4];
			diffuse[0] = (float)((material[0] >> 16) & 0xFF) * (1.0f / 255.0f);
			diffuse[1] = (float)((material[0] >> 8) & 0xFF) * (1.0f / 255.0f);
			diffuse[2] = (float)(material[0] & 0xFF) * (1.0f / 255.0f);
			diffuse[3] = (float)(material[0] >> 24) * (1.0f / 255.0f);
			if (this->alphaOverride >= 0.0f) {
				diffuse[3] = this->alphaOverride;
			}
			if (g_texIndexPerStage[0] != PartTexture(this, part->partTextureIndex)) {
				g_texIndexPerStage[0] = PartTexture(this, part->partTextureIndex);
				g_pMGameGLInterface->setTextureByIndex(0, PartTexture(this, part->partTextureIndex));
			}
			CVertexShader * context;
			material[1] &= 0xFFFFFF;
			if (material[1] == 0xFFFFFF || material[1] == 0xFF0000) {
				if (g_texIndexPerStage[1] != -1) {
					g_texIndexPerStage[1] = -1;
					g_pMGameGLInterface->setTextureByIndex(1, -1);
				}
				context = contexts[8];
			} else {
				switch (mode & 7) {
				case 7: {
					UINT period = g_materialAnimPeriods[blend];
					UINT frame = g_lpActMan->m_dwAnimStep_MAYBE % (((material[1] & 0xFF) + 1) * period) / period;
					float step = (float)((material[1] >> 8) & 0xFF) * (1.0f / 256.0f);
					uv[3] = 1.0f;
					uv[0] = 1.0f;
					uv[2] = 0.0f;
					uv[1] = 0.0f;
					if (mode == 7) {
						uv[4] = (float)frame * step;
						uv[5] = 0.0f;
					} else {
						uv[4] = 0.0f;
						uv[5] = (float)frame * step;
					}
					context = contexts[7];
					if (g_texIndexPerStage[1] != -1) {
						g_texIndexPerStage[1] = -1;
						g_pMGameGLInterface->setTextureByIndex(1, -1);
					}
					break;
				}
				case 4:
					uv[3] += this->stage1AlphaOffset;
					g_pMGameGLInterface->SetAddressMode(1, FALSE);
					stage1 = TRUE;
				case 1:
				case 2:
				case 3:
					mode &= 7;
					if (g_textureOps[1] != g_materialTextureOps[blend]) {
						g_textureOps[1] = g_materialTextureOps[blend];
						g_pMGameGLInterface->setTextureOps(1, g_materialTextureOps[blend]);
					}
					if (g_texIndexPerStage[1] != g_textureSlots.getTexIndex(this->stage1Key)) {
						g_texIndexPerStage[1] = g_textureSlots.getTexIndex(this->stage1Key);
						g_pMGameGLInterface->setTextureByIndex(1, g_textureSlots.getTexIndex(this->stage1Key));
					}
					context = contexts[mode];
					break;
				case 5:
					mode = 5;
					if (g_textureOps[1] != g_materialTextureOps[blend]) {
						g_textureOps[1] = g_materialTextureOps[blend];
						g_pMGameGLInterface->setTextureOps(1, g_materialTextureOps[blend]);
					}
					if (g_texIndexPerStage[1] != g_textureSlots.getTexIndex(this->stage1Key)) {
						g_texIndexPerStage[1] = g_textureSlots.getTexIndex(this->stage1Key);
						g_pMGameGLInterface->setTextureByIndex(1, g_textureSlots.getTexIndex(this->stage1Key));
					}
					context = contexts[5];
					context->SetShaderConstant(3, NULL, 0x40);
					break;
				case 6: {
					D3DVECTOR4 axes[2];
					vProd((D3DVECTOR *)&axes[0], (D3DVECTOR *)&g_lpMusashi->billboardAxisA_MAYBE, uv[0]);
					vProd((D3DVECTOR *)&axes[1], (D3DVECTOR *)&g_lpMusashi->billboardAxisB_MAYBE, uv[2]);
					axes[0].w = uv[1];
					axes[1].w = uv[3];
					uv[0] = axes[0].x;
					uv[1] = axes[1].x;
					uv[2] = axes[0].y;
					uv[3] = axes[1].y;
					uv[4] = axes[0].z;
					uv[5] = axes[1].z;
					uv[6] = axes[0].w;
					uv[7] = axes[1].w;
					context = contexts[6];
					g_pMGameGLInterface->SetAddressMode(1, FALSE);
					stage1 = TRUE;
					if (g_textureOps[1] != g_materialTextureOps[blend]) {
						g_textureOps[1] = g_materialTextureOps[blend];
						g_pMGameGLInterface->setTextureOps(1, g_materialTextureOps[blend]);
					}
					if (g_texIndexPerStage[1] != g_textureSlots.getTexIndex(this->stage1Key)) {
						g_texIndexPerStage[1] = g_textureSlots.getTexIndex(this->stage1Key);
						g_pMGameGLInterface->setTextureByIndex(1, g_textureSlots.getTexIndex(this->stage1Key));
					}
					mode = 6;
					break;
				}
				case 0:
					mode = 0;
					if (g_texIndexPerStage[1] != -1) {
						g_texIndexPerStage[1] = -1;
						g_pMGameGLInterface->setTextureByIndex(1, -1);
					}
					if (blend > 0) {
						g_pMGameGLInterface->SetBlendFunc(g_materialBlendFactors[blend][0], g_materialBlendFactors[blend][1]);
						if ((blend == 2 || blend == 5) && g_fogEnable != FALSE) {
							g_fogEnable = FALSE;
							g_pMGameGLInterface->setFogEnable(FALSE);
						}
					}
					context = contexts[0];
					break;
				}
			}
			if (context->SelectShader() >= 0) {
				context->SetShaderConstant(1, diffuse, 1);
				context->SetShaderConstant(2, uv, 2);
				this->entryList->DrawEntryRange(this->secondMesh->entry, part->triangles, part->firstIndex);
				g_objectCount++;
				if (mode == 0 && blend > 0) {
					g_pMGameGLInterface->SetBlendFunc(0x302, 0x303);
					if ((blend == 2 || blend == 5) && g_fogEnable != fogEnable) {
						g_fogEnable = fogEnable;
						g_pMGameGLInterface->setFogEnable(fogEnable);
					}
				}
				context->ClearShaderHandle();
			}
			if (stage1) {
				g_pMGameGLInterface->SetAddressMode(1, TRUE);
			}
		}
		if (g_texIndexPerStage[1] != -1) {
			g_texIndexPerStage[1] = -1;
			g_pMGameGLInterface->setTextureByIndex(1, -1);
		}
		if (this->flags & 0x10) {
			this->DrawSecondBufferScaled(other, g_lpMusashi->progressScaledShaders[this->shaderIndex]);
		}
	}
}

// Address: 0x0004A6C0
// Status: matching
// Progress::`scalar_deleting_destructor', generated with the vtable. The destructor body is inline in it
// under this object's /Ob2, and ~Progress (0x00048180) stays out of line for the other objects.

