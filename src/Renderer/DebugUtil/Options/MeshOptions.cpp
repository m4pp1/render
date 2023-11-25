#include "stdafx.h"
#include "Renderer/DebugUtil/Options/MeshOptions.h"
#include "Renderer/Pass/Utility/DebugGraphNode.h"

#ifdef MESH_DEBUG
DebugMeshOptions gDebugMeshOptions;

DebugMeshOptions::DebugMeshOptions()
{
	RenderSkeleton = false;
	BoneLocatorScale = 1.0f;
	BoneNameScale = 1.0f;

	RenderNormals = false;
	NormalScale = 0.5f;

	HideGeom = false;
}

// TODO: probably some kind of global debug scale for: locators, text, normals. possibly related to object matrix
void DebugMeshOptions::TweakRegister(DebugGraphNode* Node)
{
	Node->RegisterBool("Options.Mesh.Skeleton", gDebugMeshOptions.RenderSkeleton);
	Node->RegisterRangedFloat("Options.Mesh.BoneLocatorScale", gDebugMeshOptions.BoneLocatorScale, 0.1f, 10.0f);
	Node->RegisterRangedFloat("Options.Mesh.BoneNameScale", gDebugMeshOptions.BoneNameScale, 0.1f, 10.0f);

	Node->RegisterBool("Options.Mesh.Normals", gDebugMeshOptions.RenderNormals);
	Node->RegisterRangedFloat("Options.Mesh.NormalScale", gDebugMeshOptions.NormalScale, 0.1f, 10.0f);

	Node->RegisterBool("Options.Mesh.HideGeom", gDebugMeshOptions.HideGeom);
}
#endif