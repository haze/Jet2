/* JSRF Decompilation: JSRF/Player/PlayerPartPose.cpp
The object after PlayerPartSettings: the order the compiler emits PlayerPartSettings in ends there.
*/

#include "PlayerPartSettings.hpp"
#include "../Event/PlayerCameraModes.hpp" // TurnAngle
#include "../Stage/CStageRegions.hpp"
#include "../Files/Files.hpp"
#include "../Core/KeyframeAnimation.hpp"
#include <math.h>
#include "PlayerTick.hpp"
#include "../Core/CustomCharacters.hpp"
#include "../Effect/ClothGrid_MAYBE.hpp"

#if JET2_MOD_CHARACTERS
struct CustomSpringState {
	CPlayer *                owner;
	const CustomSpringFile * def;
	PlayerModel *            models[CUSTOM_SPRING_MAX_GROUPS];
	float                    pos[CUSTOM_SPRING_MAX_GROUPS][CUSTOM_SPRING_MAX_BONES][3];
	float                    prevPos[CUSTOM_SPRING_MAX_GROUPS][CUSTOM_SPRING_MAX_BONES][3];
	float                    skinMat[CUSTOM_SPRING_MAX_GROUPS][CUSTOM_SPRING_MAX_BONES][16];
	BOOL                     initialized;
};

static CustomSpringState s_customSprings[8];

static CustomSpringState * FindSpringState(CPlayer * owner, BOOL create) {
	CustomSpringState * empty = NULL;
	for (int i = 0; i < 8; i++) {
		if (s_customSprings[i].owner == owner) return &s_customSprings[i];
		if (empty == NULL && s_customSprings[i].owner == NULL) empty = &s_customSprings[i];
	}
	if (create && empty != NULL) {
		memset(empty, 0, sizeof(*empty));
		empty->owner = owner;
		return empty;
	}
	return NULL;
}

static void MulPointRowMajor(const float m[16], const float p[3], float out[3]) {
	out[0] = p[0] * m[0] + p[1] * m[4] + p[2] * m[8]  + m[12];
	out[1] = p[0] * m[1] + p[1] * m[5] + p[2] * m[9]  + m[13];
	out[2] = p[0] * m[2] + p[1] * m[6] + p[2] * m[10] + m[14];
}

static void MulDirRowMajor(const float m[16], const float v[3], float out[3]) {
	out[0] = v[0] * m[0] + v[1] * m[4] + v[2] * m[8];
	out[1] = v[0] * m[1] + v[1] * m[5] + v[2] * m[9];
	out[2] = v[0] * m[2] + v[1] * m[6] + v[2] * m[10];
}

static void Normalize3(float v[3]) {
	float l = (float)sqrt((double)(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]));
	if (l > 1e-6f) { v[0] /= l; v[1] /= l; v[2] /= l; }
	else { v[0] = 0.0f; v[1] = -1.0f; v[2] = 0.0f; }
}

// Builds 3x3 rotation R (stored as R[row][col]) rotating unit vector u onto unit vector v.
static void RotBetween3(const float u[3], const float v[3], float R[3][3]) {
	float dot = u[0] * v[0] + u[1] * v[1] + u[2] * v[2];
	if (dot > 0.9999f) {
		R[0][0] = 1; R[0][1] = 0; R[0][2] = 0;
		R[1][0] = 0; R[1][1] = 1; R[1][2] = 0;
		R[2][0] = 0; R[2][1] = 0; R[2][2] = 1;
		return;
	}
	float cx = u[1] * v[2] - u[2] * v[1];
	float cy = u[2] * v[0] - u[0] * v[2];
	float cz = u[0] * v[1] - u[1] * v[0];
	float s = (float)sqrt((double)(cx * cx + cy * cy + cz * cz));
	if (s < 1e-5f) {
		// 180-degree flip: pick an arbitrary perpendicular axis
		float ax[3] = { 1.0f, 0.0f, 0.0f };
		if (fabsf(u[0]) > 0.9f) { ax[0] = 0.0f; ax[1] = 0.0f; ax[2] = 1.0f; }
		cx = u[1] * ax[2] - u[2] * ax[1];
		cy = u[2] * ax[0] - u[0] * ax[2];
		cz = u[0] * ax[1] - u[1] * ax[0];
		s = (float)sqrt((double)(cx * cx + cy * cy + cz * cz));
		float kx = cx / s, ky = cy / s, kz = cz / s;
		R[0][0] = 2*kx*kx - 1; R[0][1] = 2*kx*ky;     R[0][2] = 2*kx*kz;
		R[1][0] = 2*ky*kx;     R[1][1] = 2*ky*ky - 1; R[1][2] = 2*ky*kz;
		R[2][0] = 2*kz*kx;     R[2][1] = 2*kz*ky;     R[2][2] = 2*kz*kz - 1;
		return;
	}
	float kx = cx / s, ky = cy / s, kz = cz / s;
	float c = dot;
	float t = 1.0f - c;
	R[0][0] = t*kx*kx + c;    R[0][1] = t*kx*ky - s*kz; R[0][2] = t*kx*kz + s*ky;
	R[1][0] = t*kx*ky + s*kz; R[1][1] = t*ky*ky + c;    R[1][2] = t*ky*kz - s*kx;
	R[2][0] = t*kx*kz - s*ky; R[2][1] = t*ky*kz + s*kx; R[2][2] = t*kz*kz + c;
}

static void PushOutSphere(float p[3], const float c[3], float r) {
	float dx = p[0] - c[0], dy = p[1] - c[1], dz = p[2] - c[2];
	float d2 = dx * dx + dy * dy + dz * dz;
	if (d2 > 1e-6f && d2 < r * r) {
		float d = (float)sqrt((double)d2);
		float k = r / d;
		p[0] = c[0] + dx * k;
		p[1] = c[1] + dy * k;
		p[2] = c[2] + dz * k;
	}
}

static void PushOutCapsule(float p[3], const float a[3], const float b[3], float r) {
	float ab[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] };
	float ap[3] = { p[0] - a[0], p[1] - a[1], p[2] - a[2] };
	float abLen2 = ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2];
	float t = 0.0f;
	if (abLen2 > 1e-6f) {
		t = (ap[0] * ab[0] + ap[1] * ab[1] + ap[2] * ab[2]) / abLen2;
		if (t < 0.0f) t = 0.0f;
		else if (t > 1.0f) t = 1.0f;
	}
	float closest[3] = { a[0] + ab[0] * t, a[1] + ab[1] * t, a[2] + ab[2] * t };
	PushOutSphere(p, closest, r);
}

// Tapered directional capsule collider for skirts/coats: always pushes out along `outDir` when a
// cloth panel drifts across the thigh centerline (so front skirt panels can never slip behind a
// forward-swinging thigh and get trapped behind the leg).
static void PushOutCapsuleDirectional(
	float p[3], const float a[3], const float b[3],
	float rA, float rB, const float outDir[3], BOOL keepOnOutSide
) {
	float ab[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] };
	float ap[3] = { p[0] - a[0], p[1] - a[1], p[2] - a[2] };
	float abLen2 = ab[0] * ab[0] + ab[1] * ab[1] + ab[2] * ab[2];
	float t = 0.0f;
	if (abLen2 > 1e-6f) {
		t = (ap[0] * ab[0] + ap[1] * ab[1] + ap[2] * ab[2]) / abLen2;
		if (t < 0.0f) t = 0.0f;
		else if (t > 1.0f) t = 1.0f;
	}
	float closest[3] = { a[0] + ab[0] * t, a[1] + ab[1] * t, a[2] + ab[2] * t };
	float r = rA + (rB - rA) * t;
	float dx = p[0] - closest[0];
	float dy = p[1] - closest[1];
	float dz = p[2] - closest[2];
	float d2 = dx * dx + dy * dy + dz * dz;
	float proj = dx * outDir[0] + dy * outDir[1] + dz * outDir[2];
	if (d2 < r * r) {
		float d = (float)sqrt((double)d2);
		if (d < 1e-5f || proj < 0.35f * d) {
			p[0] = closest[0] + outDir[0] * r;
			p[1] = closest[1] + outDir[1] * r;
			p[2] = closest[2] + outDir[2] * r;
		} else {
			float k = r / d;
			p[0] = closest[0] + dx * k;
			p[1] = closest[1] + dy * k;
			p[2] = closest[2] + dz * k;
		}
	} else if (keepOnOutSide && t > 0.01f && t < 0.99f && proj < r) {
		// Panel slipped completely behind a fast-swinging thigh: snap it back to the outer face.
		float perp2 = d2 - proj * proj;
		float band = r * 1.15f;
		if (perp2 < band * band) {
			float pushOut = r - proj;
			p[0] += outDir[0] * pushOut;
			p[1] += outDir[1] * pushOut;
			p[2] += outDir[2] * pushOut;
		}
	}
}

static void AttachCustomSprings(CPlayer * player, UINT charId) {
	const CustomSpringFile * def = HostCustomCharSprings((int)charId);
	if (def == NULL || def->groupCount == 0) return;
	CustomSpringState * st = FindSpringState(player, TRUE);
	if (st == NULL) return;
	st->def = def;
	st->initialized = FALSE;
	for (UINT g = 0; g < def->groupCount && g < CUSTOM_SPRING_MAX_GROUPS; g++) {
		st->models[g] = (PlayerModel *)FileGet(eFILETYPE_CURRENT_PLAYER, charId, 3, g);
	}
}

void FreeCustomSprings(CPlayer * player) {
	CustomSpringState * st = FindSpringState(player, FALSE);
	if (st != NULL) memset(st, 0, sizeof(*st));
}

static void StepCustomSprings(CPlayer * player, float step) {
	CustomSpringState * st = FindSpringState(player, FALSE);
	if (st == NULL || st->def == NULL || player->currentPlayerFiles[0] == NULL) return;
	PlayerModel * body = player->currentPlayerFiles[0];
	float cs = HostCustomCharScale((int)player->charID);
	if (cs <= 0.0f) cs = 1.0f;

	// Live world-space body & limb colliders built from the skater's animated bone matrices.
	// In JSRF bind space, -Z is forward (face/chest/toes) and +Z is backward (back/hair/scarf).
	float pelvisCenter[3], waistCenter[3], chestCenter[3], headCenter[3];
	float rHip[3], rKnee[3], rAnkle[3], lHip[3], lKnee[3], lAnkle[3];
	const float pelvisLocal[3] = {  0.00f, 10.30f, -0.05f };
	const float waistLocal[3]  = {  0.00f, 11.40f, -0.25f };
	const float chestLocal[3]  = {  0.00f, 13.80f, -0.35f };
	const float headLocal[3]   = {  0.00f, 16.00f, -0.15f };
	const float rHipLocal[3]   = { -0.67f, 10.60f, -0.05f };
	const float rKneeLocal[3]  = { -0.81f,  7.26f, -0.01f };
	const float rAnkleLocal[3] = { -0.93f,  3.41f,  0.09f };
	const float lHipLocal[3]   = {  0.67f, 10.60f, -0.05f };
	const float lKneeLocal[3]  = {  0.85f,  7.27f,  0.01f };
	const float lAnkleLocal[3] = {  1.01f,  3.41f,  0.13f };
	MulPointRowMajor(body->matrices[1].m,  pelvisLocal, pelvisCenter);
	MulPointRowMajor(body->matrices[8].m,  waistLocal,  waistCenter);
	MulPointRowMajor(body->matrices[9].m,  chestLocal,  chestCenter);
	MulPointRowMajor(body->matrices[11].m, headLocal,   headCenter);
	MulPointRowMajor(body->matrices[2].m,  rHipLocal,   rHip);
	MulPointRowMajor(body->matrices[3].m,  rKneeLocal,  rKnee);
	MulPointRowMajor(body->matrices[4].m,  rAnkleLocal, rAnkle);
	MulPointRowMajor(body->matrices[5].m,  lHipLocal,   lHip);
	MulPointRowMajor(body->matrices[6].m,  lKneeLocal,  lKnee);
	MulPointRowMajor(body->matrices[7].m,  lAnkleLocal, lAnkle);
	float floorY = player->position.y + 0.25f * cs;

	// World-space unit +Z (backward) vector of the chest bone for back-hair anti-clipping.
	const float * M_chest = body->matrices[9].m;
	float backAxis[3] = { M_chest[8], M_chest[9], M_chest[10] };
	Normalize3(backAxis);
	float spineCenter[3];
	const float spineLocal[3] = { 0.0f, 13.5f, 0.0f };
	MulPointRowMajor(M_chest, spineLocal, spineCenter);

	for (UINT g = 0; g < st->def->groupCount && g < CUSTOM_SPRING_MAX_GROUPS; g++) {
		const CustomSpringGroup & grp = st->def->groups[g];
		UINT count = grp.boneCount;
		if (count > CUSTOM_SPRING_MAX_BONES) count = CUSTOM_SPRING_MAX_BONES;

		// 1. Verlet integration + distance constraints + body collision
		for (UINT j = 0; j < count; j++) {
			const CustomSpringBone & b = grp.bones[j];
			// Resolve root body bone for this chain
			UINT rootIdx = j;
			while (grp.bones[rootIdx].parentIdx >= 0 && (UINT)grp.bones[rootIdx].parentIdx < count) {
				rootIdx = (UINT)grp.bones[rootIdx].parentIdx;
			}
			UINT bodyBone = grp.bones[rootIdx].parentBodyBone;
			if (bodyBone >= 20) bodyBone = 9;
			const float * M_body = body->matrices[bodyBone].m;

			float restPos[3];
			MulPointRowMajor(M_body, b.bindPos, restPos);

			if (!st->initialized || b.parentIdx < 0) {
				st->prevPos[g][j][0] = st->initialized ? st->pos[g][j][0] : restPos[0];
				st->prevPos[g][j][1] = st->initialized ? st->pos[g][j][1] : restPos[1];
				st->prevPos[g][j][2] = st->initialized ? st->pos[g][j][2] : restPos[2];
				st->pos[g][j][0] = restPos[0];
				st->pos[g][j][1] = restPos[1];
				st->pos[g][j][2] = restPos[2];
				continue;
			}

			// Hair chains (lighter gravity > -0.22) use stronger damping and softer stiffness so
			// long twintails glide smoothly without elastic bouncing on jumps/turns.
			float kept60 = b.damping;
			if (b.gravity > -0.22f && kept60 > 0.56f) kept60 = 0.56f;
			float kept = (float)pow((double)kept60, (double)step);
			float push = step;
			float grav = b.gravity * step * step;
			if (kept60 > 0.0f && kept60 < 1.0f && kept > 1e-4f) {
				// Exact framerate-independent scaling from StepClothTick (matches 60 Hz behavior at 240/480 Hz)
				push = step * (1.0f - kept) / (1.0f - kept60);
				grav = b.gravity * (kept60 / (1.0f - kept60)) * (1.0f - kept) / kept * step;
			}
			float vx = (st->pos[g][j][0] - st->prevPos[g][j][0]) * kept;
			float vy = (st->pos[g][j][1] - st->prevPos[g][j][1]) * kept;
			float vz = (st->pos[g][j][2] - st->prevPos[g][j][2]) * kept;
			// Clamp only velocity RELATIVE to the chain root's motion so skating at high speed
			// never fights the player's own translation while still preventing elastic hair bounce.
			float anchorVx = (st->pos[g][rootIdx][0] - st->prevPos[g][rootIdx][0]) * kept;
			float anchorVy = (st->pos[g][rootIdx][1] - st->prevPos[g][rootIdx][1]) * kept;
			float anchorVz = (st->pos[g][rootIdx][2] - st->prevPos[g][rootIdx][2]) * kept;
			float relVx = vx - anchorVx;
			float relVy = vy - anchorVy;
			float relVz = vz - anchorVz;
			float vMax = (b.gravity > -0.22f ? 0.45f : 0.85f) * cs * step;
			float vLen = (float)sqrt((double)(relVx * relVx + relVy * relVy + relVz * relVz));
			if (vLen > vMax && vLen > 1e-6f) {
				float vk = vMax / vLen;
				relVx *= vk; relVy *= vk; relVz *= vk;
			}
			vx = anchorVx + relVx;
			vy = anchorVy + relVy;
			vz = anchorVz + relVz;
			st->prevPos[g][j][0] = st->pos[g][j][0];
			st->prevPos[g][j][1] = st->pos[g][j][1];
			st->prevPos[g][j][2] = st->pos[g][j][2];

			// Skirts (attached to hips/pelvis) keep firmer rest-pose stiffness so they hold their
			// shape around the hips while skating; upward-arching ponytail ties / wings
			// (parent restDir.y > 0.35) stay firm so arches never fold upside-down into a zig-zag;
			// hanging hair uses softer pull; scarves hang freely.
			float baseStiff = b.stiffness;
			BOOL isSkirt = (bodyBone == 1 && b.gravity > -0.30f && b.gravity <= -0.18f);
			BOOL isUpwardArch = (b.parentIdx >= 0 && (UINT)b.parentIdx < count && grp.bones[b.parentIdx].restDir[1] > 0.35f);
			if (isUpwardArch) {
				if (baseStiff < 0.45f) baseStiff = 0.45f;
			} else if (isSkirt) {
				if (baseStiff < 0.22f) baseStiff = 0.22f;
			} else if (b.gravity > -0.22f && baseStiff > 0.045f) {
				baseStiff = 0.045f;
			}
			float stiff = (b.gravity <= -0.30f ? baseStiff * 0.15f : baseStiff) * push;
			st->pos[g][j][0] += vx + (restPos[0] - st->pos[g][j][0]) * stiff;
			st->pos[g][j][1] += vy + grav + (restPos[1] - st->pos[g][j][1]) * stiff;
			st->pos[g][j][2] += vz + (restPos[2] - st->pos[g][j][2]) * stiff;

			// Compute world-space outward radial direction of this skirt/cloth panel from hips so
			// directional leg capsules always push front panels forward, side panels outward, and
			// back panels backward (never trapping a front panel behind a forward-kicking thigh).
			float outDir[3] = { 0.0f, 0.0f, 1.0f };
			BOOL lowerBody = (bodyBone == 1 || bodyBone == 2 || bodyBone == 3 || bodyBone == 5 || bodyBone == 6);
			BOOL frontSkirt = (bodyBone == 1 && b.bindPos[2] < -0.15f);
			if (lowerBody) {
				float localOut[3] = { b.bindPos[0], 0.0f, b.bindPos[2] };
				if (localOut[0] * localOut[0] + localOut[2] * localOut[2] < 1e-4f) {
					localOut[2] = -1.0f;
				}
				const float * M_hips = body->matrices[1].m;
				outDir[0] = localOut[0] * M_hips[0] + localOut[2] * M_hips[8];
				outDir[1] = localOut[0] * M_hips[1] + localOut[2] * M_hips[9];
				outDir[2] = localOut[0] * M_hips[2] + localOut[2] * M_hips[10];
				Normalize3(outDir);
			}

			// Two constraint iterations keep cloth both outside moving limbs and at exact bone length.
			UINT pi = (UINT)b.parentIdx;
			float targetLen = b.length * cs;
			for (int iter = 0; iter < 2; iter++) {
				if (lowerBody) {
					// Skirts, coats, and leg straps collide directionally against pelvis + leg capsules.
					// Front skirt panels enforce `keepOnOutSide` on their matching thigh so skating
					// forward never lets the thigh punch through the front of the skirt.
					BOOL checkR = frontSkirt && (b.bindPos[0] <= 0.35f);
					BOOL checkL = frontSkirt && (b.bindPos[0] >= -0.35f);
					PushOutSphere(st->pos[g][j], pelvisCenter, 0.85f * cs);
					PushOutCapsuleDirectional(st->pos[g][j], rHip, rKnee, 1.05f * cs, 0.88f * cs, outDir, checkR);
					PushOutCapsuleDirectional(st->pos[g][j], lHip, lKnee, 1.05f * cs, 0.88f * cs, outDir, checkL);
					PushOutCapsuleDirectional(st->pos[g][j], rKnee, rAnkle, 0.82f * cs, 0.65f * cs, outDir, FALSE);
					PushOutCapsuleDirectional(st->pos[g][j], lKnee, lAnkle, 0.82f * cs, 0.65f * cs, outDir, FALSE);
				} else {
					// Hair, scarves, and upper-body cloth collide against torso capsule & head sphere
					PushOutCapsule(st->pos[g][j], waistCenter, chestCenter, 1.45f * cs);
					PushOutSphere(st->pos[g][j], headCenter, 1.15f * cs);
					if (st->pos[g][j][1] < pelvisCenter[1]) {
						PushOutCapsule(st->pos[g][j], rHip, rKnee, 0.85f * cs);
						PushOutCapsule(st->pos[g][j], lHip, lKnee, 0.85f * cs);
					}
				}

				// Keep back-mounted upper-body chains behind the torso's back plane
				if (b.bindPos[2] > 0.25f && (bodyBone == 9 || bodyBone == 10 || bodyBone == 11)) {
					float rel[3] = {
						st->pos[g][j][0] - spineCenter[0],
						st->pos[g][j][1] - spineCenter[1],
						st->pos[g][j][2] - spineCenter[2],
					};
					float backDot = rel[0] * backAxis[0] + rel[1] * backAxis[1] + rel[2] * backAxis[2];
					float minBack = 0.45f * cs;
					if (backDot < minBack) {
						float corr = minBack - backDot;
						st->pos[g][j][0] += backAxis[0] * corr;
						st->pos[g][j][1] += backAxis[1] * corr;
						st->pos[g][j][2] += backAxis[2] * corr;
					}
				}

				// Floor plane clamp so long skirts, straps, and coats never sink into the ground
				if (st->pos[g][j][1] < floorY) {
					st->pos[g][j][1] = floorY;
				}

				// Enforce exact bone length from parent (pin zero-length child bones directly to parent)
				float dx = st->pos[g][j][0] - st->pos[g][pi][0];
				float dy = st->pos[g][j][1] - st->pos[g][pi][1];
				float dz = st->pos[g][j][2] - st->pos[g][pi][2];
				float d = (float)sqrt((double)(dx * dx + dy * dy + dz * dz));
				if (targetLen <= 1e-5f) {
					st->pos[g][j][0] = st->pos[g][pi][0];
					st->pos[g][j][1] = st->pos[g][pi][1];
					st->pos[g][j][2] = st->pos[g][pi][2];
				} else if (d > 1e-5f) {
					float ux = dx / d, uy = dy / d, uz = dz / d;
					// Prevent sharp zig-zag kinks on thick long hair segments (e.g. Neru's ponytail)
					// by limiting single-joint bend angle ONLY when the two consecutive segments are
					// roughly aligned in bind pose (so intentional hair-tie arches are never straightened).
					int ppi = grp.bones[pi].parentIdx;
					if (!lowerBody && b.length > 2.0f && ppi >= 0 && (UINT)ppi < count && grp.bones[pi].length > 1e-3f) {
						float bp0x = grp.bones[pi].bindPos[0] - grp.bones[ppi].bindPos[0];
						float bp0y = grp.bones[pi].bindPos[1] - grp.bones[ppi].bindPos[1];
						float bp0z = grp.bones[pi].bindPos[2] - grp.bones[ppi].bindPos[2];
						float bp1x = b.bindPos[0] - grp.bones[pi].bindPos[0];
						float bp1y = b.bindPos[1] - grp.bones[pi].bindPos[1];
						float bp1z = b.bindPos[2] - grp.bones[pi].bindPos[2];
						float bl0 = (float)sqrt((double)(bp0x * bp0x + bp0y * bp0y + bp0z * bp0z));
						float bl1 = (float)sqrt((double)(bp1x * bp1x + bp1y * bp1y + bp1z * bp1z));
						float bindDot = (bl0 > 1e-4f && bl1 > 1e-4f)
							? (bp0x * bp1x + bp0y * bp1y + bp0z * bp1z) / (bl0 * bl1) : 0.0f;
						if (bindDot > 0.70f) {
							float pdx = st->pos[g][pi][0] - st->pos[g][ppi][0];
							float pdy = st->pos[g][pi][1] - st->pos[g][ppi][1];
							float pdz = st->pos[g][pi][2] - st->pos[g][ppi][2];
							float pd = (float)sqrt((double)(pdx * pdx + pdy * pdy + pdz * pdz));
							if (pd > 1e-5f) {
								float pux = pdx / pd, puy = pdy / pd, puz = pdz / pd;
								float cd = ux * pux + uy * puy + uz * puz;
								if (cd < 0.90f) {
									// Project onto the ~25-degree cone around parent segment so thick low-poly
									// ponytails (e.g. Neru's 4-5 unit segments) curve smoothly without origami kinks.
									float px_ = ux - pux * cd;
									float py_ = uy - puy * cd;
									float pz_ = uz - puz * cd;
									float pl = (float)sqrt((double)(px_ * px_ + py_ * py_ + pz_ * pz_));
									if (pl > 1e-5f) {
										const float sinMax = 0.43589f; // sqrt(1 - 0.90^2)
										ux = pux * 0.90f + (px_ / pl) * sinMax;
										uy = puy * 0.90f + (py_ / pl) * sinMax;
										uz = puz * 0.90f + (pz_ / pl) * sinMax;
									} else {
										ux = pux; uy = puy; uz = puz;
									}
								}
							}
						}
					}
					st->pos[g][j][0] = st->pos[g][pi][0] + ux * targetLen;
					st->pos[g][j][1] = st->pos[g][pi][1] + uy * targetLen;
					st->pos[g][j][2] = st->pos[g][pi][2] + uz * targetLen;
				}
			}
		}

		// 2. Build world-space skinning matrices using parallel transport along each chain
		//    so consecutive bones share a continuous twist frame (no bow-tie pinching on thick hair).
		float boneR[CUSTOM_SPRING_MAX_BONES][3][3];
		for (UINT j = 0; j < count; j++) {
			const CustomSpringBone & b = grp.bones[j];
			int childIdx = -1;
			for (UINT c = j + 1; c < count; c++) {
				if (grp.bones[c].parentIdx == (int)j) { childIdx = (int)c; break; }
			}
			// Parent rotation frame (body bone rotation for chain root, parent spring bone otherwise)
			float Rp[3][3];
			if (b.parentIdx >= 0 && (UINT)b.parentIdx < j) {
				memcpy(Rp, boneR[b.parentIdx], sizeof(Rp));
			} else {
				UINT bodyBone = b.parentBodyBone < 20 ? b.parentBodyBone : 9;
				const float * Mb = body->matrices[bodyBone].m;
				// Extract orthonormal 3x3 from row-major D3DMATRIX (divide out charScale)
				float invCs = 1.0f / cs;
				float c0[3] = { Mb[0] * invCs, Mb[1] * invCs, Mb[2] * invCs };
				float c1[3] = { Mb[4] * invCs, Mb[5] * invCs, Mb[6] * invCs };
				float c2[3] = { Mb[8] * invCs, Mb[9] * invCs, Mb[10] * invCs };
				Normalize3(c0); Normalize3(c1); Normalize3(c2);
				Rp[0][0] = c0[0]; Rp[0][1] = c1[0]; Rp[0][2] = c2[0];
				Rp[1][0] = c0[1]; Rp[1][1] = c1[1]; Rp[1][2] = c2[1];
				Rp[2][0] = c0[2]; Rp[2][1] = c1[2]; Rp[2][2] = c2[2];
			}

			float R[3][3];
			if (b.parentIdx < 0) {
				// Root bone stays rigidly aligned to its parent body bone so the collar/seam never tears or spikes
				memcpy(R, Rp, sizeof(R));
			} else {
				float curDir[3];
				if (childIdx >= 0) {
					curDir[0] = st->pos[g][childIdx][0] - st->pos[g][j][0];
					curDir[1] = st->pos[g][childIdx][1] - st->pos[g][j][1];
					curDir[2] = st->pos[g][childIdx][2] - st->pos[g][j][2];
				} else {
					UINT pi = (UINT)b.parentIdx;
					curDir[0] = st->pos[g][j][0] - st->pos[g][pi][0];
					curDir[1] = st->pos[g][j][1] - st->pos[g][pi][1];
					curDir[2] = st->pos[g][j][2] - st->pos[g][pi][2];
				}
				Normalize3(curDir);

				float predDir[3] = {
					Rp[0][0] * b.restDir[0] + Rp[0][1] * b.restDir[1] + Rp[0][2] * b.restDir[2],
					Rp[1][0] * b.restDir[0] + Rp[1][1] * b.restDir[1] + Rp[1][2] * b.restDir[2],
					Rp[2][0] * b.restDir[0] + Rp[2][1] * b.restDir[1] + Rp[2][2] * b.restDir[2],
				};
				Normalize3(predDir);
				float Rd[3][3];
				RotBetween3(predDir, curDir, Rd);
				for (int r = 0; r < 3; r++)
					for (int c = 0; c < 3; c++)
						R[r][c] = Rd[r][0] * Rp[0][c] + Rd[r][1] * Rp[1][c] + Rd[r][2] * Rp[2][c];
			}
			memcpy(boneR[j], R, sizeof(R));

			float * M = st->skinMat[g][j];
			// Row-major D3DMATRIX: v_out = v * M = (cs * R) * (v - bindPos) + pos
			M[0]  = R[0][0] * cs; M[1]  = R[1][0] * cs; M[2]  = R[2][0] * cs; M[3]  = 0.0f;
			M[4]  = R[0][1] * cs; M[5]  = R[1][1] * cs; M[6]  = R[2][1] * cs; M[7]  = 0.0f;
			M[8]  = R[0][2] * cs; M[9]  = R[1][2] * cs; M[10] = R[2][2] * cs; M[11] = 0.0f;
			float rbx = (R[0][0] * b.bindPos[0] + R[0][1] * b.bindPos[1] + R[0][2] * b.bindPos[2]) * cs;
			float rby = (R[1][0] * b.bindPos[0] + R[1][1] * b.bindPos[1] + R[1][2] * b.bindPos[2]) * cs;
			float rbz = (R[2][0] * b.bindPos[0] + R[2][1] * b.bindPos[1] + R[2][2] * b.bindPos[2]) * cs;
			M[12] = st->pos[g][j][0] - rbx;
			M[13] = st->pos[g][j][1] - rby;
			M[14] = st->pos[g][j][2] - rbz;
			M[15] = 1.0f;
		}
	}
	st->initialized = TRUE;
}

void DrawCustomSprings(CPlayer * player, float fade) {
	CustomSpringState * st = FindSpringState(player, FALSE);
	if (st == NULL || st->def == NULL || !st->initialized) return;
	for (UINT g = 0; g < st->def->groupCount && g < CUSTOM_SPRING_MAX_GROUPS; g++) {
		PlayerModel * m = st->models[g];
		if (m == NULL || m->matrices == NULL) continue;
		UINT count = st->def->groups[g].boneCount;
		if (count > m->matrixCount) count = m->matrixCount;
		for (UINT j = 0; j < count; j++) {
			PushMatrix();
			MultiMatrix(st->skinMat[g][j]);
			StoreMatrix(m->matrices[j].m);
			PopMatrix();
		}
		m->alphaOverride = fade;
		player->SetModelColour((ModelNode *)m->secondMesh, player->modelColour);
		m->shaderValues[0] = player->backTagFade_MAYBE;
		m->shaderValues[1] = player->modelShaderB_MAYBE;
		m->shaderValues[2] = player->backTagTeam_MAYBE;
		m->stage1AlphaOffset = player->regionValue;
		m->DrawAt(m);
		m->alphaOverride = 1.0f;
		player->SetModelColour((ModelNode *)m->secondMesh, (DWORD)-1);
	}
}
#endif

// The random part of a cloth's wobble is drawn once a 60 Hz frame and held for the frame's ticks: each node's swing
// and, for a cloth of one row, the turn of its side
struct ClothHeld {
	const CClothGrid_MAYBE * owner;
	float wobble[64];
	int angle[64];
};
static ClothHeld s_clothHeld[48];
static UINT s_clothNext;

static ClothHeld * ClothHeldOf(const CClothGrid_MAYBE * cloth) {
	for (UINT i = 0; i < sizeof s_clothHeld / sizeof *s_clothHeld; i++)
		if (s_clothHeld[i].owner == cloth) return &s_clothHeld[i];
	ClothHeld * held = &s_clothHeld[s_clothNext++ % (sizeof s_clothHeld / sizeof *s_clothHeld)];
	memset(held, 0, sizeof *held);
	held->owner = cloth;
	return held;
}

// CClothGrid_MAYBE::StepNodes for a tick that is a part of a 60 Hz frame (the player's cloth and hair). The step is
// the same in the same order. A node's velocity stays the move of a whole frame (the move since the last tick over
// the step), so the wobble and the winds, which go by the speed, are as strong as at 60 Hz. The velocity kept from
// step to step (velocityScale a frame) is the share that compounds to it. Every push on a node (the gravity, the
// wobble, the anchor's pull, the winds) becomes velocity at the next tick, where it is kept again, so a push of a
// tick is its frame's push times push: the share that, kept tick after tick, adds up over a frame to the velocity
// one push of the frame gave. That is (1 - kept per tick) / (1 - kept per frame) of the frame's velocity, put on in
// step's share of a frame: at 240 Hz, with velocityScale 0.6, 0.3 of the push in a quarter of a frame. Pushed by
// the tick's share alone (0.25), the cloth took 1 / 0.3 times the velocity a frame, and the wobble, which grows
// with the square of the speed, flung a scarf about. The links, the rows' spacing and the spheres are put right
// every tick, as they are every frame at 60 Hz.
static void StepClothTick(CClothGrid_MAYBE * cloth) {
	D3DVECTOR4 winds[2];
	MGLROTATE rotation;
	D3DVECTOR4 delta;
	D3DVECTOR4 side;
	ClothGridNode_MAYBE * node;
	UINT row;
	UINT i;
	UINT k;
	float step = g_playerStep;
	ClothHeld * held = ClothHeldOf(cloth);
	StoreMatrix(cloth->matrix);
	for (i = 0; i < cloth->model->matrixCount; i++) {
		PushMatrix();
		SetTranslateTransformedCoord(&cloth->model->meshes[i].nodeMatrix.m[0]);
		TransformVertex(&cloth->nodes[i].anchor.x, NULL);
		TransformNormal(&cloth->nodes[i].up.x, &cloth->nodes[i].alongDir.x);
		TransformNormal(&winds[0].x, &cloth->winds[0].x);
		TransformNormal(&winds[1].x, &cloth->winds[1].x);
		PopMatrix();
		if (cloth->flags & 1) {
			cloth->nodes[i].position = cloth->nodes[i].anchor;
			cloth->nodes[i].previous = cloth->nodes[i].anchor;
		}
	}
	if ((cloth->flags & 1) == 0) {
		float kept = cloth->velocityScale;
		float gravity = cloth->gravity * step;
		float push = step;
		if (kept > 0.0f && kept < 1.0f) {
			float keptTick = (float)pow((double)kept, (double)step);
			push = step * (1.0f - keptTick) / (1.0f - kept);
			gravity = cloth->gravity * (kept / (1.0f - kept)) * (1.0f - keptTick) / keptTick;
			kept = keptTick;
		}
		float pull = cloth->anchorPull * push;
		node = cloth->nodes;
		node->position = node->anchor;
		node++;
		if (g_playerFrame) {
			cloth->wobblePhase += 0x800;
		}
		int phase = cloth->wobblePhase;
		UINT free = 0;
		for (row = 0; row < cloth->rows; row++) {
			node->position = node->anchor;
			node++;
			for (UINT column = 1; column < cloth->columns; column++, free++) {
				float * wobble = &held->wobble[free & 63];
				int * angle = &held->angle[free & 63];
				node->velocity.y -= gravity;
				vAddProd(&node->position, &node->velocity, kept * step);
				float speed = vNorm(&node->velocity);
				if (g_playerFrame) {
					phase += rint(FRandom() * 16384.0f);
					*wobble = Sin(phase);
				}
				float swing = (float)column * *wobble;
				float amount = (float)(swing * cloth->wobbleStrength) * speed * speed * push;
				if (cloth->rows > 1) {
					TransformNormal(&side.x, &node->normal.x);
				} else {
					D3DVECTOR up = node->up;
					if (up.z != 0.0f) {
						side.x = 1.0f;
						side.y = 1.0f;
						side.z = -((up.x + up.y) / up.z);
					} else if (up.y != 0.0f) {
						side.x = 1.0f;
						side.z = 1.0f;
						side.y = -((up.z + up.x) / up.y);
					} else {
						side.y = 1.0f;
						side.z = 1.0f;
						side.x = -((up.z + up.y) / up.x);
					}
					vNormalized((D3DVECTOR *)&side, (D3DVECTOR *)&side);
					rotation.axis[0] = up.x;
					rotation.axis[1] = up.y;
					rotation.axis[2] = up.z;
					if (g_playerFrame) {
						*angle = rint(FRandom() * 32768.0f);
					}
					rotation.angle = *angle;
					PushIdentityMatrix();
					Rotate(&rotation);
					TransformNormal(&side.x, &side.x);
					PopMatrix();
				}
				vAddProd(&node->position, (D3DVECTOR *)&side, amount);
				vDiff((D3DVECTOR *)&delta, &node->anchor, &node->position);
				vAddProd(&node->position, (D3DVECTOR *)&delta, pull);
				if (row == 0) {
					vAddProd(&node->position, (D3DVECTOR *)&winds[0], speed * cloth->windStrength * push);
				} else if (row == cloth->rows - 1) {
					vAddProd(&node->position, (D3DVECTOR *)&winds[1], speed * cloth->windStrength * push);
				}
				node++;
			}
		}
		node = cloth->nodes + 1;
		for (row = 0; row < cloth->rows; row++) {
			for (UINT column = 0; column < cloth->columns - 1; column++) {
				vDiff((D3DVECTOR *)&delta, &node[1].position, &node->position);
				float length = node[1].alongLength;
				vMultNorm((D3DVECTOR *)&delta, (D3DVECTOR *)&delta, length);
				vSum(&node[1].position, &node->position, (D3DVECTOR *)&delta);
				node++;
			}
			node++;
		}
		node = cloth->nodes + 1;
		for (row = 0; row < cloth->rows - 1; row++) {
			node++;
			for (UINT column = 1; column < cloth->columns; column++) {
				vDiff((D3DVECTOR *)&delta, &node[cloth->columns].position, &node->position);
				float length = vNormalizedEx((D3DVECTOR *)&delta, (D3DVECTOR *)&delta);
				if (length != 0.0f) {
					length = (length - node->downLength) * 0.5f;
					vAddProd(&node->position, (D3DVECTOR *)&delta, length);
					vAddProd(&node[cloth->columns].position, (D3DVECTOR *)&delta, -length);
				}
				node++;
			}
		}
		for (k = 0; k < cloth->vectorCount; k++) {
			ProgressMesh * mesh = cloth->model->meshes + 1;
			node = cloth->nodes + 1;
			for (row = 0; row < cloth->rows; row++) {
				node++;
				mesh++;
				for (UINT column = 1; column < cloth->columns; column++) {
					float radius = mesh->sphere.w + cloth->vectors[k].w;
					if (vDist(&node->position, (D3DVECTOR *)&cloth->vectors[k]) < radius) {
						vDiff((D3DVECTOR *)&delta, &node->position, (D3DVECTOR *)&cloth->vectors[k]);
						vMultNorm((D3DVECTOR *)&delta, (D3DVECTOR *)&delta, radius);
						vSum(&node->position, (D3DVECTOR *)&cloth->vectors[k], (D3DVECTOR *)&delta);
					}
					node++;
					mesh++;
				}
			}
		}
		node = cloth->nodes;
		for (i = 0; i < cloth->model->matrixCount; i++) {
			node->velocity.x = (node->position.x - node->previous.x) / step;
			node->velocity.y = (node->position.y - node->previous.y) / step;
			node->velocity.z = (node->position.z - node->previous.z) / step;
			node->previous = node->position;
			node++;
		}
	} else {
		cloth->flags &= ~1;
	}
	cloth->vectorCount = 0;
}

#define ABS(x) ((x) < 0 ? -(x) : (x))
void __stdcall DrawPointForAction(int point);

// Draw phase 7 gets the distance (z) of the point for the sort, phase 8 marks
// the point as drawn.
// Address: 0x0009CBE0
// Status: matching
void PointDrawAction::DrawListDefault(unsigned phase) {
	switch (phase) {
	case 7: {
		PushMatrix();
		D3DVECTOR4 position;
		SetTranslateTransformedCoord(&g_pointRegistry.FindPoint(this->point)->position.x);
		TransformVertex(&position.x, NULL);
		this->m_fZ = position.z;
		PopMatrix();
		break;
	}
	case 8:
		DrawPointForAction(this->point);
		break;
	}
}

// Gets the files of the character from the current player file: the 13 models
// (0), the shadow model (2) and the one at 1, the ten models of the parts (3,
// each made a CClothGrid_MAYBE and given the settings of its part), the 329 files
// of type 4 and the four of type 8; then makes the poses of the animation
// 0xD8 (0xDA when the character has none) that the skating states play
// (pose, currentPose, previousPose and the scratch poses up to 0x9BC) and puts the first of
// them on the model.
// Address: 0x0009CC40
// Status: matching
// Each field reads the part through this->parts again: the stores into the grid can alias
// the player's part pointer, so parts is reloaded after each store.
void CPlayer::attachCurrentPlayerFiles_MAYBE(UINT charId) {
	UINT i = 0;
	PlayerModel * __ptr32 * file = this->currentPlayerFiles;   // port: 32-bit pointers (x64)
	do {
		*file = (PlayerModel *)FileGet(eFILETYPE_CURRENT_PLAYER, charId, 0, i);
		i++;
		file++;
	} while (i < 13);
	this->shadowModel = (PlayerModel *)FileGet(eFILETYPE_CURRENT_PLAYER, charId, 2, 0);
	this->overlayModel_MAYBE = (PlayerModel *)FileGet(eFILETYPE_CURRENT_PLAYER, charId, 1, 0);
#if JET2_MOD_CHARACTERS
	if (charId >= CUSTOM_CHAR_BASE_ID && HostCustomCharSprings((int)charId) != NULL) {
		for (UINT part = 0; part < 10; part++) this->partObjects[part] = NULL;
		AttachCustomSprings(this, charId);
	} else
#endif
	for (UINT part = 0; part < 10; part++) {
		Progress * model = (Progress *)FileGet(eFILETYPE_CURRENT_PLAYER, charId, 3, part);
		if (model != NULL) {
			this->partObjects[part] = new CClothGrid_MAYBE(model);
			if (this->partObjects[part] != NULL) {
				this->partObjects[part]->MakeGrid();
				if (this->parts[part].shown != 0) {
					this->partObjects[part]->gravity = this->parts[part].gravity;
					this->partObjects[part]->velocityScale = this->parts[part].velocityScale;
					this->partObjects[part]->anchorPull = this->parts[part].anchorPull;
					this->partObjects[part]->windStrength = this->parts[part].windStrength;
					this->partObjects[part]->winds[0].x = this->parts[part].firstWindX;
					this->partObjects[part]->winds[0].y = this->parts[part].firstWindY;
					this->partObjects[part]->winds[0].z = this->parts[part].firstWindZ;
					this->partObjects[part]->winds[0].w = 0.0f;
					this->partObjects[part]->winds[1].x = this->parts[part].lastWindX;
					this->partObjects[part]->winds[1].y = this->parts[part].lastWindY;
					this->partObjects[part]->winds[1].z = this->parts[part].lastWindZ;
					this->partObjects[part]->winds[1].w = 0.0f;
					this->partObjects[part]->wobbleStrength = this->parts[part].wobbleStrength;
					model->height = this->parts[part].modelHeight;
					this->partObjects[part]->PlaceNodesOnMeshes();
				}
			}
		} else {
			this->partObjects[part] = NULL;
		}
	}
	i = 0;
	Motion * __ptr32 * many = this->animationFiles;   // port: 32-bit pointers (x64)
	do {
		*many = (Motion *)FileGet(eFILETYPE_CURRENT_PLAYER, charId, 4, i);
		i++;
		many++;
	} while (i < 0x149);
	i = 0;
	void * __ptr32 * also = this->alsoCurrentPlayerFiles;   // port: 32-bit pointers (x64)
	do {
		*also = FileGet(eFILETYPE_CURRENT_PLAYER, charId, 8, i);
		i++;
		also++;
	} while (i < 4);
	Motion * animation = EntryAnimation(0xD8, 1);
	if (animation == NULL) {
		animation = EntryAnimation(0xDA, 1);
	}
	this->pose = NewAnimation(animation, 1);
	this->currentPose = NewAnimation(animation, 1);
	this->previousPose = NewAnimation(animation, 1);
	this->scratchPoseA = NewAnimation(animation, 1);
	this->scratchPoseB = NewAnimation(animation, 1);
	this->slowSkatePose = NewAnimation(animation, 1);
	this->fastSkatePose = NewAnimation(animation, 1);
	this->scratchPoseC_MAYBE = NewAnimation(animation, 1);
	PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, animation, 0.0f);
	PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->previousPose, 0, animation, 0.0f);
	PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->pose, 0, animation, 0.0f);
	this->scratchPoseD_MAYBE = NewAnimation(animation, 1);
	PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->scratchPoseD_MAYBE, 0, animation, 0.0f);
}
#undef PART_AT

// Frees the poses that attachCurrentPlayerFiles_MAYBE made.

// Address: 0x0009CF70
// Status: matching
void CPlayer::FreePoses() {
	operator_delete_wrapper(this->pose);
	operator_delete_wrapper(this->currentPose);
	operator_delete_wrapper(this->previousPose);
	operator_delete_wrapper(this->scratchPoseA);
	operator_delete_wrapper(this->scratchPoseB);
	operator_delete_wrapper(this->slowSkatePose);
	operator_delete_wrapper(this->fastSkatePose);
	operator_delete_wrapper(this->scratchPoseC_MAYBE);
	operator_delete_wrapper(this->scratchPoseD_MAYBE);
}

// Every 60 frames of frameCounter the first of the three values at 0xF8C falls
// back from 1 to 2 for the frames 0-5 and 21-25 of the second (a blink).
// Address: 0x0009CFF0
// Status: matching
void CPlayer::Blink() {
	if (this->partModels[0] == 1) {
		UINT phase = this->frameCounter % 0x3C;
		if (phase <= 5) {
			this->partModels[0] = 2;
		}
		if (phase >= 0x15 && phase <= 0x19) {
			this->partModels[0] = 2;
		}
	}
}

// Address: 0x0009D030
// Status: matching
void CPlayer::PoseTableAnimation() {
	int animation = GetStateEntry(this->currentAnimation)->firstAnimation;
	float * frame = &this->animationFrame;
	addModOrClamp(EntryAnimation(animation, 0), frame, GetStateEntry(this->currentAnimation)->firstStep * g_playerStep, FALSE);
	PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(animation, 0), *frame);
	this->poseAnimation = animation;
	this->animationFlags = GetAnimationFlags(animation);
}

// Address: 0x0009D0C0
// Status: matching
void CPlayer::PoseSlopeBlend() {
	if (this->mirrored != 0) {
		addModOrClamp(EntryAnimation(0x4C, 0), &this->animationFrame, GetStateEntry(this->currentAnimation)->firstStep * g_playerStep, FALSE);
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(0x4C, 0), this->animationFrame);
		this->poseAnimation = 0x4C;
		this->animationFlags = 0;
		return;
	}
	int speed = this->slopeAngle < 0 ? -this->slopeAngle : this->slopeAngle;
	float target;
	if (speed < 0x18E3) {
		target = (float)speed * 0.00015696124f;
	} else {
		target = 1.0f;
	}
	if (target > this->slopeBlend) {
		this->slopeBlend = this->slopeBlend + 0.06f * g_playerStep;
	}
	if (target < this->slopeBlend) {
		this->slopeBlend = this->slopeBlend - 0.06f * g_playerStep;
	}
	float difference = this->slopeBlend - target;
	if (difference < 0.0f) {
		difference = -difference;
	}
	if (difference <= 0.06 * g_playerStep) {
		this->slopeBlend = target;
	}
	addModOrClamp(EntryAnimation(0xE, 0), &this->animationFrame, GetStateEntry(this->currentAnimation)->firstStep * g_playerStep, FALSE);
	PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(0xE, 0), this->animationFrame, EntryAnimation(0xF, 0), this->animationFrame, this->slopeBlend);
	this->poseAnimation = 0xE;
	this->animationFlags = 0;
}

// Address: 0x0009D260
// Status: matching
void CPlayer::PoseSkating() {
	if (this->mirrored != 0) {
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->slowSkatePose, 0, EntryAnimation(0x49, 0), this->animationFrame);
		this->animationFlags = 0;
		this->poseAnimation = 0x49;
		return;
	}
	if (this->speedForwards < 0.46296296f) {
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->scratchPoseA, 0, EntryAnimation(4, 0), this->animationFrame);
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->scratchPoseB, 0, EntryAnimation(6, 0), this->animationFrame);
	} else if (this->speedForwards < 0.9259259f) {
		float blend = (this->speedForwards - 0.46296296f) * 2.16f;
		PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->scratchPoseA, 0, EntryAnimation(4, 0), this->animationFrame, EntryAnimation(5, 0), this->animationFrame, blend);
		PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->scratchPoseB, 0, EntryAnimation(6, 0), this->animationFrame, EntryAnimation(7, 0), this->animationFrame, blend);
	} else {
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->scratchPoseA, 0, EntryAnimation(5, 0), this->animationFrame);
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->scratchPoseB, 0, EntryAnimation(7, 0), this->animationFrame);
	}
	this->poseAnimation = 3;
	int lower;
	int upper;
	float blend;
	if (this->speedForwards < 0.23148148f) {
		lower = 0;
		upper = 0;
		this->poseAnimation = 0;
		blend = 0.0f;
	} else if (this->speedForwards < 0.46296296f) {
		blend = (this->speedForwards - 0.23148148f) * 4.32f;
		lower = 0;
		upper = 1;
		this->poseAnimation = 0;
	} else if (this->speedForwards < 0.9259259f) {
		blend = (this->speedForwards - 0.46296296f) * 2.16f;
		lower = 1;
		upper = 2;
	} else if (this->speedForwards < 1.1574074f) {
		blend = (this->speedForwards - 0.9259259f) * 4.32f;
		lower = 2;
		upper = 3;
	} else {
		lower = 3;
		upper = 3;
		blend = 0.0f;
	}
	PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->slowSkatePose, 0, EntryAnimation(lower, 0), this->animationFrame, EntryAnimation(upper, 0), this->animationFrame, blend);
	if (this->boostPoseWeight > 0.0f) {
		PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->slowSkatePose, 0, this->slowSkatePose, 0.0f, EntryAnimation(8, 0), this->animationFrame, this->boostPoseWeight);
		this->poseAnimation = 8;
	}
	if (this->stickLean >= 0.0f) {
		PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->slowSkatePose, 0, this->slowSkatePose, 0.0f, this->scratchPoseA, 0.0f, this->stickLean);
	} else if (this->stickLean < 0.0f) {
		PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->slowSkatePose, 0, this->slowSkatePose, 0.0f, this->scratchPoseB, 0.0f, -this->stickLean);
	}
	this->animationFlags = 0;
}

// The animationFlags reset is written once after the if/else: VC7 duplicates it into
// both return paths and keeps the zero in ebx for the whole function (pushes of
// every 0 and 0.0f argument). Written in each path with an early return, every
// zero is an immediate instead.
// Address: 0x0009D5E0
// Status: matching
void CPlayer::PoseSkatingFast() {
	if (this->mirrored != 0) {
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->fastSkatePose, 0, EntryAnimation(0x49, 0), this->animationFrame);
	} else {
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->scratchPoseA, 0, EntryAnimation(5, 0), this->animationFrame);
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->scratchPoseB, 0, EntryAnimation(7, 0), this->animationFrame);
		int lower;
		int upper;
		float blend;
		if (this->speedForwards < 0.46296296f) {
			lower = 2;
			upper = 2;
			blend = 0.0f;
		} else if (this->speedForwards < 1.1574074f) {
			blend = (this->speedForwards - 0.46296296f) * 1.44f;
			lower = 2;
			upper = 3;
		} else {
			lower = 3;
			upper = 3;
			blend = 0.0f;
		}
		PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->fastSkatePose, 0, EntryAnimation(lower, 0), this->animationFrame, EntryAnimation(upper, 0), this->animationFrame, blend);
		if (this->boostPoseWeight > 0.0f) {
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->fastSkatePose, 0, this->fastSkatePose, 0.0f, EntryAnimation(8, 0), this->animationFrame, this->boostPoseWeight);
		}
		if (this->stickLean >= 0.0f) {
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->fastSkatePose, 0, this->fastSkatePose, 0.0f, this->scratchPoseA, 0.0f, this->stickLean);
		} else if (this->stickLean < 0.0f) {
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->fastSkatePose, 0, this->fastSkatePose, 0.0f, this->scratchPoseB, 0.0f, -this->stickLean);
		}
	}
	this->animationFlags = 0;
}

// Address: 0x0009D7E0
// Status: matching
void CPlayer::PoseFirstFrame() {
	if (this->mirrored != 0) {
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(0x4D, 0), 0.0f);
		this->poseAnimation = 0x4D;
		this->animationFlags = 0;
		return;
	}
	PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(0x12, 0), 0.0f);
	this->poseAnimation = 0x12;
	this->animationFlags = 0;
}

// Address: 0x0009D870
// Status: matching
void CPlayer::PoseBySlope() {
	if (this->mirrored != 0) {
		if (this->slopeAngle < 0) {
			PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(0x70, 0), this->contactRatio);
			this->animationFlags = 0;
			this->poseAnimation = 0x70;
			return;
		}
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(0x6F, 0), this->contactRatio);
		this->animationFlags = 0;
		this->poseAnimation = 0x6F;
		return;
	}
	if (this->slopeAngle < 0) {
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(0x41, 0), this->contactRatio);
		this->animationFlags = 0;
		this->poseAnimation = 0x41;
		return;
	}
	PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(0x40, 0), this->contactRatio);
	this->animationFlags = 0;
	this->poseAnimation = 0x40;
}

// Address: 0x0009D990
// Status: matching
void CPlayer::PoseTurnBlend() {
	int turn = ABS(AngleDiff(this->angleY, this->downHeading));
	float rate;
	if (this->speedForwards < 0.23148148f) {
		rate = 0.5f;
	} else {
		rate = this->speedForwards * 2.16f;
	}
	if (turn < 0x4000) {
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(0, 0), this->animationFrame);
		this->poseAnimation = 0;
	} else if (turn < 0x6AAA) {
		PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(0, 0), this->animationFrame, EntryAnimation(0x78, 0), this->animationFrame, (float)(turn - 0x4000) * 9.155832e-05f);
		this->poseAnimation = turn < 0x5555 ? 0 : 0x78;
	} else {
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(0x78, 0), this->animationFrame);
		this->poseAnimation = 0x78;
	}
	addModOrClamp(EntryAnimation(0, 0), &this->animationFrame, rate * g_playerStep, FALSE);
	this->animationFlags = 0;
}

// Address: 0x0009DB30
// Status: matching
void CPlayer::PoseHandplantHold() {
	float rate;
	if (this->speedForwards < 0.23148148f) {
		rate = 0.5f;
	} else {
		rate = this->speedForwards * 2.16f;
	}
	PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(0x79, 0), this->animationFrame);
	addModOrClamp(EntryAnimation(0x79, 0), &this->animationFrame, rate * g_playerStep, FALSE);
	this->poseAnimation = 0x79;
	this->animationFlags = 0;
}

// Each outcome sets all of its fields: VC7 hoists the pair common to both
// outcomes of addModOrClamp above the branch, emits it reversed, and pops edi
// before it.
// Address: 0x0009DBD0
// Status: matching
void CPlayer::PlayOneShotAnimation() {
	if (this->eventPose != 0) {
		float * frame = &this->eventFrame;
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, this->eventPose, *frame);
		if (addModOrClamp(this->eventPose, frame, 0.5f * g_playerStep, TRUE) == 0) {
			this->poseAnimation = -1;
			this->animationFlags = 0;
		} else {
			this->poseAnimation = -1;
			this->animationFlags = 0;
			this->animationDone = 1;
		}
	} else {
		this->poseAnimation = -1;
		this->animationFlags = 0;
		this->animationDone = 1;
	}
}

// The entry of the table of the player's movement states for the current state (currentAnimation)
#define STATE_ENTRY(player) ((player)->GetStateEntry((player)->currentAnimation))

// Animation state of the movement table entry (currentAnimation): 0 plays the first animation of the
// entry and starts the blend, 1 blends into the following one with the curve of blendCurve,
// 2 plays it. The original allocates edi to the first animation and ebx to the following
// one, and spills the latter to [esp + 0x1c] while the frame pointer takes its register in
// state 0. That needs state 2 written with one tail after its if/else: VC7 copies the tail
// into both paths itself but counts the uses of `next` once, so `next` weighs less than
// state 0's `frame`. With the tail written in each path ours kept `next` in a register.
// The 16-byte aligned point is why the original has a frame pointer. If the animation kind of
// the entry is neither 0, 1 nor 2 the blend is uninitialized (original defect).
// The curve kind is a switch (case 2 laid out before cases 0 and 1, as in the original),
// and `next >= 0` is the then-branch.
// Address: 0x0009DC60
// Status: matching
void CPlayer::AnimateMovement() {
	int anim = STATE_ENTRY(this)->firstAnimation;
	int next = STATE_ENTRY(this)->followAnimation;
	switch (this->blendPhase) {
	case 2: {
		float * frame = &this->animationFrame;
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(next, 0), *frame);
		if (IsAnimationOnce(next) == 0) {
			addModOrClamp(EntryAnimation(next, 0), frame, STATE_ENTRY(this)->followStep * g_playerStep, FALSE);
		} else {
			this->animationDone = addModOrClamp(EntryAnimation(next, 0), frame, STATE_ENTRY(this)->followStep * g_playerStep, TRUE);
		}
		this->poseAnimation = next;
		this->animationFlags = GetAnimationFlags(next);
		return;
	}
	case 1: {
		__declspec(align(16)) D3DVECTOR4 point;
		float blend;
		switch (STATE_ENTRY(this)->followBlendKind) {
		case 0:
		case 1:
			blend = this->blendProgress;
			break;
		case 2:
			this->blendCurve->GetPoint(&point, this->blendProgress);
			blend = point.y;
			break;
		}
		PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(anim, 0), this->blendFromFrame, EntryAnimation(next, 0), 0.0f, blend);
		this->animationFlags = GetAnimationFlags(anim);
		this->blendProgress = STATE_ENTRY(this)->followBlendStep * g_playerStep + this->blendProgress;
		if (this->blendProgress >= 1.0f) {
			this->blendPhase = 2;
			this->blendProgress = 1.0f;
		}
		this->poseAnimation = next;
		this->animationFlags = GetAnimationFlags(next);
		return;
	}
	case 0: {
		float * frame = &this->animationFrame;
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(anim, 0), *frame);
		this->animationProgress = *frame / (float)EntryAnimation(anim, 0)->frames;
		if (IsAnimationOnce(anim) == 0) {
			addModOrClamp(EntryAnimation(anim, 0), frame, STATE_ENTRY(this)->firstStep * g_playerStep, FALSE);
		} else if (addModOrClamp(EntryAnimation(anim, 0), frame, STATE_ENTRY(this)->firstStep * g_playerStep, TRUE)) {
			if (next >= 0) {
				this->blendFromFrame = *frame;
				this->blendProgress = STATE_ENTRY(this)->followBlendStep * g_playerStep;
				this->blendPhase = 1;
				*frame = 0.0f;
			} else {
				this->animationDone = 1;
			}
		}
		this->poseAnimation = anim;
		this->animationFlags = GetAnimationFlags(anim);
		return;
	}
	}
}

// AnimateMovement with the lean of the player (steerFactor, smoothed toward SteerFactor at the end)
// blended into each pose by EntryAnimationVariant (kind 1 right, 2 left).
// The animation frame is the member written at each use, not a `float * frame` local as in
// AnimateMovement. With the local, VC7 keeps next in a register through state 0 and addresses
// the frame as [esi + 0xE80]; with the member, &animationFrame takes edi in state 0 and next is
// spilled there (stored at [esp + 0x1c] before the switch), as in the original.
// Address: 0x0009DF80
// Status: matching
void CPlayer::AnimateMovementLean() {
	int anim = STATE_ENTRY(this)->firstAnimation;
	int next = STATE_ENTRY(this)->followAnimation;
	switch (this->blendPhase) {
	case 0:
		if (this->steerFactor > 0.0f) {
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimationVariant(anim, 0), this->animationFrame, EntryAnimationVariant(anim, 1), this->animationFrame, this->steerFactor);
		} else if (this->steerFactor < 0.0f) {
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimationVariant(anim, 0), this->animationFrame, EntryAnimationVariant(anim, 2), this->animationFrame, -this->steerFactor);
		} else {
			PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(anim, 0), this->animationFrame);
		}
		this->animationProgress = this->animationFrame / (float)EntryAnimation(anim, 0)->frames;
		if (IsAnimationOnce(anim) == 0) {
			addModOrClamp(EntryAnimation(anim, 0), &this->animationFrame, STATE_ENTRY(this)->firstStep * g_playerStep, FALSE);
		} else if (addModOrClamp(EntryAnimation(anim, 0), &this->animationFrame, STATE_ENTRY(this)->firstStep * g_playerStep, TRUE)) {
			if (next >= 0) {
				this->blendFromFrame = this->animationFrame;
				this->blendProgress = STATE_ENTRY(this)->followBlendStep * g_playerStep;
				this->blendPhase = 1;
				this->animationFrame = 0.0f;
			} else {
				this->animationDone = 1;
			}
		}
		this->poseAnimation = anim;
		this->animationFlags = GetAnimationFlags(anim);
		break;
	case 1: {
		__declspec(align(16)) D3DVECTOR4 point;
		float blend;
		switch (STATE_ENTRY(this)->followBlendKind) {
		case 0:
		case 1:
			blend = this->blendProgress;
			break;
		case 2:
			this->blendCurve->GetPoint(&point, this->blendProgress);
			blend = point.y;
			break;
		}
		if (this->steerFactor > 0.0f) {
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->scratchPoseA, 0, EntryAnimationVariant(anim, 0), this->blendFromFrame, EntryAnimationVariant(anim, 1), this->blendFromFrame, this->steerFactor);
		} else if (this->steerFactor < 0.0f) {
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->scratchPoseA, 0, EntryAnimationVariant(anim, 0), this->blendFromFrame, EntryAnimationVariant(anim, 2), this->blendFromFrame, -this->steerFactor);
		} else {
			PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->scratchPoseA, 0, EntryAnimationVariant(anim, 0), this->blendFromFrame);
		}
		if (this->steerFactor > 0.0f) {
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->scratchPoseB, 0, EntryAnimationVariant(next, 0), 0.0f, EntryAnimationVariant(next, 1), 0.0f, this->steerFactor);
		} else if (this->steerFactor < 0.0f) {
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->scratchPoseB, 0, EntryAnimationVariant(next, 0), 0.0f, EntryAnimationVariant(next, 2), 0.0f, -this->steerFactor);
		} else {
			PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->scratchPoseB, 0, EntryAnimationVariant(next, 0), 0.0f);
		}
		PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, this->scratchPoseA, 0.0f, this->scratchPoseB, 0.0f, blend);
		this->animationFlags = GetAnimationFlags(anim);
		this->blendProgress = STATE_ENTRY(this)->followBlendStep * g_playerStep + this->blendProgress;
		if (this->blendProgress >= 1.0f) {
			this->blendPhase = 2;
			this->blendProgress = 1.0f;
		}
		this->poseAnimation = next;
		this->animationFlags = GetAnimationFlags(next);
		break;
	}
	case 2:
		if (this->steerFactor > 0.0f) {
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimationVariant(next, 0), this->animationFrame, EntryAnimationVariant(next, 1), this->animationFrame, this->steerFactor);
		} else if (this->steerFactor < 0.0f) {
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimationVariant(next, 0), this->animationFrame, EntryAnimationVariant(next, 2), this->animationFrame, -this->steerFactor);
		} else {
			PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimation(next, 0), this->animationFrame);
		}
		if (IsAnimationOnce(next) == 0) {
			addModOrClamp(EntryAnimation(next, 0), &this->animationFrame, STATE_ENTRY(this)->followStep * g_playerStep, FALSE);
		} else {
			this->animationDone = addModOrClamp(EntryAnimation(next, 0), &this->animationFrame, STATE_ENTRY(this)->followStep * g_playerStep, TRUE);
		}
		this->poseAnimation = next;
		this->animationFlags = GetAnimationFlags(next);
		break;
	}
	float target = this->SteerFactor();
	if (target > this->steerFactor) {
		this->steerFactor = this->steerFactor + 0.05f * g_playerStep;
		if (this->steerFactor > target) {
			this->steerFactor = target;
		}
	} else if (target < this->steerFactor) {
		this->steerFactor = this->steerFactor - 0.05f * g_playerStep;
		if (this->steerFactor < target) {
			this->steerFactor = target;
		}
	}
}

// The same states without the loop of the animations: the lean is blended into the pose of
// the following animation (state 1) or into scratchPoseB (state 0), then both poses into currentPose.
// Address: 0x0009E5A0
// Status: matching
void CPlayer::AnimateMovementNoLoop() {
	int anim = STATE_ENTRY(this)->firstAnimation;
	int next = STATE_ENTRY(this)->followAnimation;
	switch (this->blendPhase) {
	case 0: {
		float * frame = &this->animationFrame;
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->scratchPoseA, 0, EntryAnimation(anim, 0), *frame);
		if (this->skateLean > 0.0f) {
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->scratchPoseB, 0, EntryAnimationVariant(next, 0), 0.0f, EntryAnimationVariant(next, 1), 0.0f, this->skateLean);
		} else if (this->skateLean < 0.0f) {
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->scratchPoseB, 0, EntryAnimationVariant(next, 0), 0.0f, EntryAnimationVariant(next, 2), 0.0f, -this->skateLean);
		} else {
			PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->scratchPoseB, 0, EntryAnimationVariant(next, 0), 0.0f);
		}
		float ratio = *frame / (float)EntryAnimation(anim, 0)->frames;
		this->animationProgress = ratio;
		PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, this->scratchPoseA, 0.0f, this->scratchPoseB, 0.0f, ratio);
		if (addModOrClamp(EntryAnimation(anim, 0), frame, STATE_ENTRY(this)->firstStep * g_playerStep, TRUE)) {
			if (next >= 0) {
				this->blendPhase = 1;
				*frame = 0.0f;
			} else {
				this->animationDone = 1;
			}
		}
		this->poseAnimation = anim;
		this->animationFlags = GetAnimationFlags(anim);
		return;
	}
	case 1: {
		float * frame = &this->animationFrame;
		if (this->skateLean > 0.0f) {
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimationVariant(next, 0), *frame, EntryAnimationVariant(next, 1), *frame, this->skateLean);
		} else if (this->skateLean < 0.0f) {
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimationVariant(next, 0), *frame, EntryAnimationVariant(next, 2), *frame, -this->skateLean);
		} else {
			PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, EntryAnimationVariant(next, 0), *frame);
		}
		if (IsAnimationOnce(next) == 0) {
			addModOrClamp(EntryAnimation(next, 0), frame, STATE_ENTRY(this)->followStep * g_playerStep, FALSE);
			this->poseAnimation = next;
			this->animationFlags = GetAnimationFlags(next);
			return;
		}
		this->animationDone = addModOrClamp(EntryAnimation(next, 0), frame, STATE_ENTRY(this)->followStep * g_playerStep, TRUE);
		this->poseAnimation = next;
		this->animationFlags = GetAnimationFlags(next);
		return;
	}
	}
}

// Address: 0x0009E8E0
// Status: matching
void CPlayer::SetLayerAnimation(int clip, int frameCount) {
	this->layerAnimation = clip;
	this->layerFramesLeft = frameCount;
	this->layerFrame = 0.0f;
	this->layerWeight = 0;
}

// The entry of the movement table for a state
#define STATE_AT(player, id) ((player)->GetStateEntry(id))

// Graphics settings of the trail of the player (GST_GIZA_*, eGRAPHICSSETTINGTYPE)
#define GIZA(x) g_graphicsSettings.getGraphicsSetting((eGRAPHICSSETTINGTYPE)(x))

// Updates the player's pose each frame. First, when the state changes (requestedAnimation differs from
// the current currentAnimation): the bookkeeping of the turn (the root bone's angle moves into
// angleY, the speeds flip), the mirror of the state and the blend into the new state. Then
// the update function of the state (the first value of the table entry) runs: 3 and 4
// (skating, with the lean of speed and boost), 9, 10 and 13 check the frame
// tables at 0x0020E740-0x0020E7CB for a rise from 0 to 1 and start TrickSound. Then the
// pose is made (the blend of the state's animation into the previous pose, the
// animation flags of the frame), the layers of other animations are added with weights
// that rise and fall (IsAnimationOnce: played once or looping; EntryAnimation: the animation for
// the tired or the fresh player): actionAnimation and actionFramesLeft, sprayPlaying (a tag spray, ends by
// itself), layerAnimation, the lean of CountSetEntries, carryAnimation. The three model values and the
// flags that the layers carry are applied last. The angles follow their targets, the sounds
// start and stop, the bones of the pose are copied into attachPointsWorld, the trail shape follows
// the speed (streakIntensity_MAYBE) and the parts of parts are placed on their owners.
// The original has a 16-byte aligned frame (the point of the curve at blendCurve, as in
// AnimateMovement), and keeps the default of the animation flags in locals (1, 5 and 9 mean none).
// The turn-around test reads currentAnimation itself in both halves: written on the local
// `previous`, VC7 knows the second half (previous == 7) fails after previous == 6 and
// threads that edge past it, which moves the second half and the store of 1.0 to the end
// of the block. The switch cases are in the original's layout order (2 after 3 and 4,
// 6, 7 and 12 after 11). In the two `animationSpeed * firstStep` paths of states 3 and 4 the
// table entry is a local taken before the product: each path keeps its own call of
// GetStateEntry and loads animationSpeed after it, and both jump into the fmul [eax + 4] of the
// lean path. The curve kind is a switch and the frame flags test has `animation >= 0`
// as the then-branch (the original's block order).
// The flag list loop is a `for` that indexes the lists of frameFlagLists in the body: VC7 reloads
// frameFlagLists for the bottom test and starts its pointer after the guard; a walking pointer
// in a do/while hoists &count instead, and that also cost the second half its ebx zero.
// The parts of parts are indexed, the owners walked by a
// pointer. Several tests are written in the original's block order (sprayingBigTag_MAYBE != 0, the
// sound handle cases, the stamina case written twice so VC7 cross-jumps the
// StartTiredLoop call, `speedForwards < thresh` first); the handle is reread from the member
// (one load before the branch), and the frame limit is written at both uses (kept on the FPU).
// The owners of the parts loop are indexed, not walked: the compiler's own pointer gets its
// zero between the lea and the spill, as the original. The point loop before it is a do/while
// with `offset` in the first expression only: those two set the base/index order of the point
// loop and the parts loop, which flip at different thresholds of one counter upstream.
// `(this->animationSpeed * 1.0f)` in the two plain blend paths emits no code: the constant folds
// away and leaves a pseudo-op (0x267, no bytes, inferred to be a float conversion). The paths
// merge before it, so the block starts with that pseudo-op and the fmul. Those two fill the
// cycle's issue slots, the load of the timer is issued alone, and only then does
// `mov eax,[esi+0xE60]; cmp eax,ebx` fold back into `cmp [esi+0xE60],ebx`. Without the factor the load pairs with the fmul and stays split.
// `(x + 0.0f)` and `(1.0f * x)` match too, while `x * 1.0f * k` and `1.0f * x * k` without the parentheses do not.
// Address: 0x0009E910
// Status: matching
// Quality: stand-in (the attach points reached by raw byte offsets, the carry frame read through casts, a factor of 1.0f and a declspec-aligned local that only schedule the code, and a goto into a case)
void CPlayer::UpdatePose() {
	float oldFrame = this->animationFrame;
	this->animationFlags = 0;
	if (this->requestedAnimation != this->currentAnimation) {
		PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->previousPose, 0, this->pose, 0.0f);
		BOOL keepFrame = (STATE_AT(this, this->currentAnimation)->flags & 1) && this->requestedAnimation == 0x11;
		if ((STATE_AT(this, this->currentAnimation)->flags & 2) && !keepFrame && STATE_AT(this, this->requestedAnimation)->poseKind != 8) {
			if (this->mirrored != 0) {
				short * bone = (short *)this->previousPose->keys->arrays.rotation;
				if (bone != 0) {
					UINT angle = bone[1] + 0x8000 + this->angleY;
					this->angleY = angle;
					this->someAngleXZ = angle;
					bone[1] = (short)0x8000;
				}
			} else {
				short * bone = (short *)this->previousPose->keys->arrays.rotation;
				if (bone != 0) {
					UINT angle = bone[1] + this->angleY;
					this->angleY = angle;
					this->someAngleXZ = angle;
					bone[1] = 0;
				}
			}
		}
		if (STATE_AT(this, this->requestedAnimation)->flags & 0x40) {
			short * bone = (short *)this->previousPose->keys->arrays.rotation;
			if (bone != 0) {
				UINT angle = bone[1] + this->angleY;
				this->angleY = angle;
				this->someAngleXZ = angle;
				bone[1] = 0;
			}
			this->speedForwards = this->speedForwards * -1.0f;
			this->deceleration = this->deceleration * -1.0f;
		}
		// the blend's first step is this tick's share, as its later ones are
		this->blendWeight = STATE_AT(this, this->requestedAnimation)->blendStep * g_playerStep;
		int previous = this->currentAnimation;
		if ((this->currentAnimation == 6 && this->requestedAnimation == 7) || (this->currentAnimation == 7 && this->requestedAnimation == 6)) {
			this->blendWeight = 1.0f;
		} else {
			if (!keepFrame) {
				this->animationFrame = 0.0f;
			}
			if (this->requestedAnimation == 7) {
				this->fastSkateBlend = 1.0f;
			}
			if (this->requestedAnimation == 6) {
				this->fastSkateBlend = 0.0f;
			}
		}
		this->blendPhase = 0;
		if (this->requestedAnimation == 4) {
			int speed = ABS(this->slopeAngle);
			if (speed < 0x18E3) {
				this->slopeBlend = (float)speed * 0.00015696124f;
			} else {
				this->slopeBlend = 1.0f;
			}
		}
		if (this->requestedAnimation != 0x13) {
			if (STATE_AT(this, previous)->flags & 8) {
				this->mirrored = 1;
			} else if (STATE_AT(this, this->currentAnimation)->flags & 0x20) {
				this->mirrored = 0;
			}
			if (STATE_AT(this, this->requestedAnimation)->flags & 4) {
				this->mirrored = 1;
			} else if (STATE_AT(this, this->requestedAnimation)->flags & 0x10) {
				this->mirrored = 0;
			}
		}
	}
	this->animationDone = 0;
	this->currentAnimation = this->requestedAnimation;
	this->poseAnimation = -1;
	BYTE keyA;
	BYTE keyB;
	float blend;
	switch (STATE_AT(this, this->requestedAnimation)->poseKind) {
	case 0:
		this->PoseTableAnimation();
		break;
	case 1:
		this->PoseSlopeBlend();
		break;
	case 3:
	case 4:
		if (((this->dashTimer > 0 || this->boostTimer > 0) && this->ramTimer == 0 && this->tiredTimer == 0)) {
			this->boostPoseWeight = this->boostPoseWeight + 0.083333336f * g_playerStep;
			if (this->boostPoseWeight > 1.0f) {
				this->boostPoseWeight = 1.0f;
			}
		} else {
			this->boostPoseWeight = this->boostPoseWeight - 0.083333336f * g_playerStep;
			if (this->boostPoseWeight < 0.0f) {
				this->boostPoseWeight = 0.0f;
			}
		}
		this->PoseSkating();
		this->PoseSkatingFast();
		PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->currentPose, 0, this->slowSkatePose, 0.0f, this->fastSkatePose, 0.0f, this->fastSkateBlend);
		if (this->boostPoseWeight > 0.0f && this->mirrored == 0) {
			this->animationFlags = this->animationFlags | 0x4000;
		}
		if (this->speedForwards < 0.9259259f) {
			this->fastSkateBlend = this->fastSkateBlend - 0.083333336f * g_playerStep;
			if (this->fastSkateBlend < 0.0f) {
				this->fastSkateBlend = 0.0f;
			}
			PlayerStateEntry * entry = STATE_AT(this, this->currentAnimation);
			blend = ((this->animationSpeed * 1.0f) * entry->firstStep);
		} else {
			this->fastSkateBlend = this->fastSkateBlend + 0.083333336f * g_playerStep;
			if (this->fastSkateBlend > 1.0f) {
				this->fastSkateBlend = 1.0f;
			}
			if (ABS(this->stickLean) < 0.1f) {
				PlayerStateEntry * entry = STATE_AT(this, this->currentAnimation);
				blend = ((this->animationSpeed * 1.0f) * entry->firstStep);
			} else {
				float lean = ABS(this->stickLean);
				blend = ((lean + 1.0f) * STATE_AT(this, this->currentAnimation)->firstStep);
			}
		}
		if (this->boostTimer > 0) {
			blend = 0.8f;
		} else if (this->dashTimer > 0) {
			blend = 0.65f;
		} else if (this->CountSetEntries() != 0 || blend > 1.0f) {
			blend = 1.0f;
		}
		keyA = g_skateSoundFramesA_MAYBE[(int)this->animationFrame];
		keyB = g_skateSoundFramesB_MAYBE[(int)this->animationFrame];
		addModOrClamp(EntryAnimation(0, 0), &this->animationFrame, blend * g_playerStep, FALSE);
		goto checkKeys;
	case 2:
		this->PoseFirstFrame();
		break;
	case 5:
		this->PoseBySlope();
		break;
	case 9:
		keyA = g_turnSoundFramesA_MAYBE[(int)this->animationFrame];
		keyB = g_turnSoundFramesB_MAYBE[(int)this->animationFrame];
		this->PoseTurnBlend();
		{
			int frame = (int)this->animationFrame;
			BYTE nextB = g_turnSoundFramesB_MAYBE[frame];
			if ((keyA == 0 && g_turnSoundFramesA_MAYBE[frame] == 1) || (keyB == 0 && nextB == 1)) {
				this->TrickSound(1);
			}
		}
		break;
	case 10:
		keyA = g_handplantSoundFrames_MAYBE[(int)this->animationFrame];
		this->PoseHandplantHold();
		if (keyA == 0 && g_handplantSoundFrames_MAYBE[(int)this->animationFrame] == 1) {
			this->TrickSound(1);
		}
		break;
	case 11:
		this->PlayOneShotAnimation();
		break;
	case 6:
		this->AnimateMovement();
		break;
	case 7:
		this->AnimateMovementLean();
		break;
	case 12:
		this->AnimateMovementNoLoop();
		break;
	case 13:
		keyA = g_skateSoundFramesA_MAYBE[(int)this->animationFrame];
		keyB = g_skateSoundFramesB_MAYBE[(int)this->animationFrame];
		this->AnimateMovement();
	checkKeys:
		{
			int frame = (int)this->animationFrame;
			BYTE nextB = g_skateSoundFramesB_MAYBE[frame];
			if ((keyA == 0 && g_skateSoundFramesA_MAYBE[frame] == 1) || (keyB == 0 && nextB == 1)) {
				this->TrickSound(0);
			}
		}
		break;
	}

	// The pose from the blend of the state
	if (this->currentAnimation == 0xC3) {
		if (this->transitionWeight < 1.0f) {
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->pose, 0, this->previousPose, 0.0f, this->currentPose, 0.0f, this->transitionWeight);
			this->transitionWeight = g_playerStep / (this->transitionSeconds * 60.0f) + this->transitionWeight;
		} else {
			PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->pose, 0, this->currentPose, 0.0f);
		}
	} else {
		if (this->blendWeight < 1.0f) {
			__declspec(align(16)) D3DVECTOR4 point;
			float weight;
			switch (STATE_AT(this, this->currentAnimation)->blendKind) {
			case 0:
			case 1:
				weight = this->blendWeight;
				break;
			case 2:
				this->blendCurve->GetPoint(&point, this->blendWeight);
				weight = point.y;
				break;
			}
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->pose, 0, this->previousPose, 0.0f, this->currentPose, 0.0f, weight);
			this->blendWeight = STATE_AT(this, this->currentAnimation)->blendStep * g_playerStep + this->blendWeight;
		} else {
			PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->pose, 0, this->currentPose, 0.0f);
		}
	}

	// The model values and flags of the animation
	int animation = this->poseAnimation;
	if (animation >= 0) {
		AnimationPartRecord * frameFlags = &this->animationParts[animation];
		this->partModels[0] = frameFlags->models[0];
		this->partModels[1] = frameFlags->models[1];
		this->partModels[2] = frameFlags->models[2];
		this->animationFlags = this->animationFlags | frameFlags->flags;
	} else {
		this->partModels[0] = 1;
		this->partModels[1] = 5;
		this->partModels[2] = 9;
	}
	int sequence = this->EntryAnimationIndex(animation);
	for (UINT i = 0; i < this->frameFlagLists->count; i++) {
		PlayerFlagList * list = &this->frameFlagLists->lists[i];
		if (list->animation == sequence) {
			UINT frame = (UINT)this->animationFrame;
			if (frame < list->count) {
				this->partModels[0] = list->flags[frame * 4];
				this->partModels[1] = list->flags[frame * 4 + 1];
				this->partModels[2] = list->flags[frame * 4 + 2];
				this->animationFlags = this->animationFlags | list->flags[frame * 4 + 3];
			}
		}
	}
	if (this->movementState == 0x19) {
		DWORD value = g_lpActMan->GetGlobal((eGLOBAL)0x193);
		if (value != 0xFFFFFFFF) {
			this->partModels[0] = g_partModel0Variants_MAYBE[value];
		}
		value = g_lpActMan->GetGlobal((eGLOBAL)0x194);
		if (value != 0xFFFFFFFF) {
			this->partModels[1] = g_partModel1Variants_MAYBE[value];
		}
		value = g_lpActMan->GetGlobal((eGLOBAL)0x195);
		if (value != 0xFFFFFFFF) {
			this->partModels[2] = g_partModel2Variants_MAYBE[value];
		}
	}

	// Layers of other animations, each with a weight that rises while it plays and falls after
	if (this->layersDisabled == 0) {
		int modelA = 1;
		int modelB = 5;
		int modelC = 9;
		UINT flags = 0;
		if (this->actionFramesLeft > 0) {
			this->actionWeight = this->actionWeight + 1.0f * g_playerStep;
			if (this->actionWeight > 1.0f) {
				this->actionWeight = 1.0f;
			}
			if (g_playerFrame) {
				this->actionFramesLeft = this->actionFramesLeft - 1;
			}
		} else if (this->actionWeight > 0.0f) {
			this->actionWeight = this->actionWeight - 1.0f * g_playerStep;
			if (this->actionWeight < 0.0f) {
				this->actionWeight = 0.0f;
			}
		}
		if (this->actionWeight > 0.0f) {
			AnimationPartRecord * frameFlags = &this->animationParts[this->actionAnimation];
			if (frameFlags->models[0] != 1) {
				modelA = frameFlags->models[0];
			}
			if (frameFlags->models[1] != 5) {
				modelB = frameFlags->models[1];
			}
			if (frameFlags->models[2] != 9) {
				modelC = frameFlags->models[2];
			}
			flags = frameFlags->flags;
			if (IsAnimationOnce(this->actionAnimation) == 0) {
				addModOrClamp(EntryAnimation(this->actionAnimation, 0), &this->actionFrame, 0.5f * g_playerStep, FALSE);
			} else {
				addModOrClamp(EntryAnimation(this->actionAnimation, 0), &this->actionFrame, 0.5f * g_playerStep, TRUE);
			}
			PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->scratchPoseA, 0, this->pose, 0.0f);
			PoseTree(this->currentPlayerFiles[0]->meshes, this->scratchPoseA, 0, this->scratchPoseA, 0, EntryAnimation(this->actionAnimation, 0), this->actionFrame);
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->pose, 0, this->pose, 0.0f, this->scratchPoseA, 0.0f, this->actionWeight);
		}
		if (this->sprayPlaying != 0 || this->sprayWeight > 0.0f) {
			if (this->sprayPlaying != 0) {
				AnimationPartRecord * frameFlags = &this->animationParts[this->sprayAnimation];
				if (frameFlags->models[0] != 1) {
					modelA = frameFlags->models[0];
				}
				if (frameFlags->models[1] != 5) {
					modelB = frameFlags->models[1];
				}
				if (frameFlags->models[2] != 9) {
					modelC = frameFlags->models[2];
				}
				flags = flags | frameFlags->flags;
				if (this->sprayingBigTag_MAYBE != 0) {
					this->animationFlags = this->animationFlags | 0x40;
				} else {
					this->animationFlags = this->animationFlags | 0x20;
				}
				this->sprayWeight = this->sprayWeight + 0.083333336f * g_playerStep;
				if (this->sprayWeight > 1.0f) {
					this->sprayWeight = 1.0f;
				}
				if (addModOrClamp(EntryAnimation(this->sprayAnimation, 0), &this->sprayFrame, 0.5f * g_playerStep, TRUE)) {
					this->sprayingBigTag_MAYBE = 0;
					this->sprayPlaying = 0;
					this->tagOutline = 0;
				}
			} else {
				this->sprayWeight = this->sprayWeight - 0.083333336f * g_playerStep;
				if (this->sprayWeight < 0.0f) {
					this->sprayWeight = 0.0f;
				}
			}
			PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->scratchPoseA, 0, this->pose, 0.0f);
			PoseTree(this->currentPlayerFiles[0]->meshes, this->scratchPoseA, 0, this->scratchPoseA, 0, EntryAnimation(this->sprayAnimation, 0), this->sprayFrame);
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->pose, 0, this->pose, 0.0f, this->scratchPoseA, 0.0f, this->sprayWeight);
		}
		if (this->layerFramesLeft > 0) {
			this->layerWeight = this->layerWeight + 0.083333336f * g_playerStep;
			if (this->layerWeight > 1.0f) {
				this->layerWeight = 1.0f;
			}
			if (g_playerFrame) {
				this->layerFramesLeft = this->layerFramesLeft - 1;
			}
		} else if (this->layerWeight > 0.0f) {
			this->layerWeight = this->layerWeight - 0.083333336f * g_playerStep;
			if (this->layerWeight < 0.0f) {
				this->layerWeight = 0.0f;
			}
		}
		if (this->layerWeight > 0.0f) {
			AnimationPartRecord * frameFlags = &this->animationParts[this->layerAnimation];
			if (frameFlags->models[0] != 1) {
				modelA = frameFlags->models[0];
			}
			if (frameFlags->models[1] != 5) {
				modelB = frameFlags->models[1];
			}
			if (frameFlags->models[2] != 9) {
				modelC = frameFlags->models[2];
			}
			flags = flags | frameFlags->flags;
			if (IsAnimationOnce(this->layerAnimation) == 0) {
				addModOrClamp(EntryAnimation(this->layerAnimation, 0), &this->layerFrame, 0.5f * g_playerStep, FALSE);
			} else {
				addModOrClamp(EntryAnimation(this->layerAnimation, 0), &this->layerFrame, 0.5f * g_playerStep, TRUE);
			}
			PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->scratchPoseA, 0, this->pose, 0.0f);
			PoseTree(this->currentPlayerFiles[0]->meshes, this->scratchPoseA, 0, this->scratchPoseA, 0, EntryAnimation(this->layerAnimation, 0), this->layerFrame);
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->pose, 0, this->pose, 0.0f, this->scratchPoseA, 0.0f, this->layerWeight);
		}
		if (this->CountSetEntries() != 0) {
			this->holdLayerWeight = this->holdLayerWeight + 0.083333336f * g_playerStep;
			if (this->holdLayerWeight > 1.0f) {
				this->holdLayerWeight = 1.0f;
			}
		} else {
			this->holdLayerWeight = this->holdLayerWeight - 0.083333336f * g_playerStep;
			if (this->holdLayerWeight < 0.0f) {
				this->holdLayerWeight = 0.0f;
			}
		}
		if (this->holdLayerWeight > 0.0f) {
			if (this->animationParts[0xEF].models[0] != 1) {
				modelA = this->animationParts[0xEF].models[0];
			}
			if (this->animationParts[0xEF].models[1] != 5) {
				modelB = this->animationParts[0xEF].models[1];
			}
			if (this->animationParts[0xEF].models[2] != 9) {
				modelC = this->animationParts[0xEF].models[2];
			}
			flags = flags | this->animationParts[0xEF].flags;
			addModOrClamp(EntryAnimation(0xEF, 0), &this->holdLayerFrame, 0.5f * g_playerStep, FALSE);
			PoseTreeAtTime(this->currentPlayerFiles[0]->meshes, this->scratchPoseA, 0, this->pose, 0.0f);
			PoseTree(this->currentPlayerFiles[0]->meshes, this->scratchPoseA, 0, this->scratchPoseA, 0, EntryAnimation(0xEF, 0), this->holdLayerFrame);
			PoseTreeBlend(this->currentPlayerFiles[0]->meshes, this->pose, 0, this->pose, 0.0f, this->scratchPoseA, 0.0f, this->holdLayerWeight);
		}
		if (this->carryAnimation > 0) {
			switch (this->currentAnimation) {
			case 0xB9:
			case 0xBA:
			case 0xC4:
			case 0xC5:
			case 0xC6:
				break;
			default: {
				AnimationPartRecord * frameFlags = &this->animationParts[this->carryAnimation];
				if (frameFlags->models[0] != 1) {
					modelA = frameFlags->models[0];
				}
				if (frameFlags->models[1] != 5) {
					modelB = frameFlags->models[1];
				}
				if (frameFlags->models[2] != 9) {
					modelC = frameFlags->models[2];
				}
				flags = flags | frameFlags->flags;
				if (IsAnimationOnce(this->carryAnimation) == 0) {
					addModOrClamp(EntryAnimation(this->carryAnimation, 0), (float *)&this->carryFrame, 0.5f * g_playerStep, FALSE);
				} else if (addModOrClamp(EntryAnimation(this->carryAnimation, 0), (float *)&this->carryFrame, 0.5f * g_playerStep, TRUE)) {
					this->carryAnimation = 0x10F;
					this->carryFrame = 0;
				}
				PoseTree(this->currentPlayerFiles[0]->meshes, this->pose, 0, this->pose, 0, EntryAnimation(this->carryAnimation, 0), *(float *)&this->carryFrame);
				break;
			}
			}
		}
		if (modelA != 1) {
			this->partModels[0] = modelA;
		}
		if (modelB != 5) {
			this->partModels[1] = modelB;
		}
		if (modelC != 9) {
			this->partModels[2] = modelC;
		}
		this->animationFlags = this->animationFlags | flags;
	}

	// The angles follow their targets
	this->someAngleYZ = TurnAngle(this->someAngleYZ, this->angleX, PlayerShare(&PlayerTickOf(this)->shareRestX, ABS(AngleDiff(this->someAngleYZ, this->angleX)), 5));
	this->someAngleXZ = TurnAngle(this->someAngleXZ, this->angleY, PlayerWhole(&PlayerTickOf(this)->leanRest, 0x71C));
	this->someAngleXY = TurnAngle(this->someAngleXY, this->angleZ, PlayerShare(&PlayerTickOf(this)->shareRestZ, ABS(AngleDiff(this->someAngleXY, this->angleZ)), 5));

	// The sounds of the movement flags
	if (this->animationFlags & 3) {
		UINT id = (UINT)this->railFlags >> 16;
		if (this->moveLoopSound < 0) {
			this->moveLoopSound = this->PlayMoveLoop(id);
			this->moveLoopKind = id;
		} else if (this->moveLoopKind != id) {
			StopSound(this->moveLoopSound);
			this->moveLoopSound = this->PlayMoveLoop(id);
			this->moveLoopKind = id;
		} else if (IsSoundPlaying(this->moveLoopSound) != 0) {
			SetSoundPosition3D(this->moveLoopSound, &this->position);
		} else {
			this->moveLoopSound = this->PlayMoveLoop(this->moveLoopKind);
		}
	} else if (this->moveLoopSound >= 0) {
		StopSound(this->moveLoopSound);
		this->moveLoopSound = -1;
	}
	this->FollowLoopSound();
	FollowPlayerSounds(this);   // port: the rest of the player's sounds follow them too
	if ((this->animationFlags & 0x80) && this->stamina < this->stats->tiredStamina) {
		if (this->tiredLoopSound < 0) {
			this->tiredLoopSound = this->StartTiredLoop();
		} else if (IsSoundPlaying(this->tiredLoopSound) != 0) {
			SetSoundPosition3D(this->tiredLoopSound, &this->position);
		} else {
			this->tiredLoopSound = this->StartTiredLoop();
		}
	} else if (this->tiredLoopSound >= 0) {
		StopSound(this->tiredLoopSound);
		this->tiredLoopSound = -1;
	}
	if ((this->animationFlags & 0x100) && oldFrame < this->stats->voiceSeconds_MAYBE * 30.0f && this->stats->voiceSeconds_MAYBE * 30.0f <= this->animationFrame) {
		this->PlayAnimationVoice();
	}
	if (this->animationLocked != 0 && this->animationDone != 0) {
		this->animationLocked = 0;
	}

	// The pose is drawn once to place the bones, then the points of the player follow them
	PushIdentityMatrix();
	SetTranslateTransformedCoord(&this->position.x);
	RotateX(this->someAngleYZ);
	RotateZ(this->someAngleXY);
	RotateY(this->someAngleXZ + 0x8000);
#if JET2_MOD_CHARACTERS
	if (this->charID >= CUSTOM_CHAR_BASE_ID) {
		float yo = HostCustomCharYOffset((int)this->charID);
		if (yo != 0.0f) SetTranslateTransformed(0.0f, yo, 0.0f);
		float cs = HostCustomCharScale((int)this->charID);
		if (cs != 1.0f) Scale(cs, cs, cs);
	}
#endif
	this->currentPlayerFiles[0]->Animate(this->pose, 0.0f);
	PopMatrix();
	UINT point = 0;
	do {
		PushIdentityMatrix();
		UINT offset = point * 16;
		this->currentPlayerFiles[0]->LoadMeshMatrix(*(UINT *)((BYTE *)this->attachPoints + offset + 0xC));
		TransformVertex((float *)&this->attachPointsWorld[point], (float *)((BYTE *)this->attachPoints + point * 16));
		if (point == 0xB) {
			float up[3];
			up[0] = 0.0f;
			up[1] = 1.0f;
			up[2] = 0.0f;
			TransformNormal(&this->upDirection.x, up);
		}
		PopMatrix();
		point++;
	} while (point < 0x15);

	// The trail: its direction and length from the last position, and the shape that follows the speed
	float giza = 0.0f;
	float shrink = 1.0f;
	float growth = 1.0f;
	// the move of this tick, as much as a frame's
	vDiff(&this->moveVector, &this->position, &PlayerTickOf(this)->tickFrom);
	this->moveLength = vNorm(&this->moveVector) / g_playerStep;
	if (this->moveLength > 0.0f) {
		vNormalized(&this->moveVector, &this->moveVector);
	} else {
		this->moveVector.x = 0.0f;
		this->moveVector.y = 0.0f;
		this->moveVector.z = 0.0f;
	}
	switch (STATE_AT(this, this->currentAnimation)->trailKind) {
	case 0:
		giza = 0.0f;
		shrink = GIZA(0x28);
		break;
	case 1:
		if (this->speedForwards < this->stats->move[0].trickJumpThresh) {
			giza = 0.0f;
		} else {
			giza = GIZA(0x2A) * this->moveLength * this->moveLength;
		}
		shrink = GIZA(0x2C);
		growth = GIZA(0x2B);
		break;
	case 2:
		if (this->speedForwards < this->stats->move[0].trickJumpThresh) {
			giza = 0.0f;
		} else {
			giza = GIZA(0x2E) * this->moveLength * this->moveLength;
		}
		shrink = GIZA(0x30);
		growth = GIZA(0x2F);
		break;
	case 3:
		giza = GIZA(0x32) * this->moveLength * this->moveLength;
		shrink = GIZA(0x34);
		growth = GIZA(0x33);
		break;
	case 4:
		giza = GIZA(0x36) * this->moveLength * this->moveLength;
		shrink = GIZA(0x38);
		growth = GIZA(0x37);
		break;
	}
	if (this->streakIntensity_MAYBE > giza) {
		this->streakIntensity_MAYBE = this->streakIntensity_MAYBE - shrink * g_playerStep;
		if (this->streakIntensity_MAYBE < giza) {
			this->streakIntensity_MAYBE = giza;
		}
	}
	if (this->streakIntensity_MAYBE < giza) {
		this->streakIntensity_MAYBE = growth * g_playerStep + this->streakIntensity_MAYBE;
		if (this->streakIntensity_MAYBE > giza) {
			this->streakIntensity_MAYBE = giza;
		}
	}

	// Places the parts of parts on their owners (eight points, then the node of the part); their cloth steps every
	// tick by the tick's share of a frame
	PushMatrix();
	for (UINT part = 0; part < 10; part++) {
		if (this->partObjects[part] != 0 && this->parts[part].shown != 0) {
			for (UINT bone = 0; bone < 8; bone++) {
				if (this->parts[part].bones[bone].enabled != 0) {
					float vertex[4];
					this->currentPlayerFiles[this->modelIndex]->LoadMeshMatrix(this->parts[part].bones[bone].node);
					TransformVertex(vertex, this->parts[part].bones[bone].position);
					vertex[3] = this->parts[part].bones[bone].radius_MAYBE;
					this->partObjects[part]->AddVector(vertex);
				}
			}
			this->currentPlayerFiles[this->modelIndex]->LoadMeshMatrix(this->parts[part].node);
			if (g_playerStep == 1.0f) {
				this->partObjects[part]->StepNodes();
			} else {
				StepClothTick(this->partObjects[part]);
			}
		}
	}
	PopMatrix();
#if JET2_MOD_CHARACTERS
	if (this->charID >= CUSTOM_CHAR_BASE_ID) {
		StepCustomSprings(this, g_playerStep);
	}
#endif

	// The tag outline, light and wetness values for the model
	this->backTagTeam_MAYBE = 1.75f;
	this->modelShaderD_MAYBE = 1.75f;
	this->backTagFade_MAYBE = 0.0f;
	this->modelShaderB_MAYBE = 0.0f;
	if (this->hasBackTag != 0) {
		CSysTagManagerChild * tag = g_lpTagManager.FindTag(this->backTagId);
		if (tag != 0) {
			this->backTagFade_MAYBE = 1.0f - tag->stamina / tag->maxStamina;
			this->backTagTeam_MAYBE = (float)(tag->frontTagState & 7) * 0.25f;
		}
	}
	this->region = g_stageRegions.FindRegion(&this->position, this->region);
	this->regionValue = g_stageRegions.GetRegionValue(&this->position, this->region);
}

// Address: 0x0020E740
BYTE g_skateSoundFramesA_MAYBE[0x1C] = { 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

// Address: 0x0020E75C
BYTE g_skateSoundFramesB_MAYBE[0x1C] = { 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };

// Address: 0x0020E778
BYTE g_turnSoundFramesA_MAYBE[0x1C] = { 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

// Address: 0x0020E794
BYTE g_turnSoundFramesB_MAYBE[0x1C] = { 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };

// Address: 0x0020E7B0
BYTE g_handplantSoundFrames_MAYBE[0x1C] = { 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

// Address: 0x0020E7D0
float g_easeCurvePoints_MAYBE[67] = {
	0.0f, 0.0f, 0.0f, 0.184f, 0.0f, 0.0f, 0.35f, 0.0f,
	0.0f, 0.5f, 0.0f, 0.0f, 0.629f, 0.0f, 0.0f, 0.741f,
	0.0f, 0.0f, 0.833f, 0.0f, 0.0f, 0.905f, 0.0f, 0.0f,
	0.958f, 0.0f, 0.0f, 0.99f, 0.0f, 0.0f, 1.0f, 0.0f,
	0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.01f, 0.0f, 0.0f,
	0.027f, 0.0f, 0.0f, 0.064f, 0.0f, 0.0f, 0.121f, 0.0f,
	0.0f, 0.199f, 0.0f, 0.0f, 0.301f, 0.0f, 0.0f, 0.43f,
	0.0f, 0.0f, 0.588f, 0.0f, 0.0f, 0.777f, 0.0f, 0.0f,
	1.0f, 0.0f, 0.0f
};

// Address: 0x0020E8DC
UINT g_partModel0Variants_MAYBE[4] = {
	1, 2, 3, 4
};

// Address: 0x0020E8EC
UINT g_partModel1Variants_MAYBE[4] = {
	5, 6, 7, 8
};

// Address: 0x0020E8FC
UINT g_partModel2Variants_MAYBE[4] = {
	9, 0xa, 0xb, 0xc
};

