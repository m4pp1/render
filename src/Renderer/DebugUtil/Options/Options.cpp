#include "stdafx.h"
#include "Renderer/DebugUtil/Options/Options.h"
#include "Renderer/DebugUtil/Options/MeshOptions.h"
#include "Renderer/DebugUtil/Options/LightOptions.h"
#include "Renderer/DebugUtil/Options/SceneOptions.h"
#include "Renderer/Pass/Utility/DebugGraphNode.h"

#ifdef MESH_DEBUG
DebugMeshOptions gDebugMeshOptions;
#endif

#ifdef LIGHT_DEBUG
DebugLightOptions gDebugLightOptions;
#endif

#ifdef SCENE_DEBUG
DebugSceneOptions gDebugSceneOptions;
#endif

// TODO: probably some kind of global debug scale for: locators, text, normals. possibly related to object matrix
DebugOptionsTweak::DebugOptionsTweak()
{
	// any optional overrides needed for protracted debugging sessions go here
	#if defined(MESH_DEBUG) && 1 // dragon
	gDebugMeshOptions.BoneLocatorScale = 0.1f;
	gDebugMeshOptions.BoneNameScale = 0.02f;
	gDebugMeshOptions.RenderSkeleton = true;
	#endif

	#ifdef MESH_DEBUG
	RegisterBool("Options.Mesh.Skeleton", gDebugMeshOptions.RenderSkeleton);
	RegisterRangedFloat("Options.Mesh.BoneLocatorScale", gDebugMeshOptions.BoneLocatorScale, 0.1f, 10.0f);
	RegisterRangedFloat("Options.Mesh.BoneNameScale", gDebugMeshOptions.BoneNameScale, 0.01f, 10.0f);

	RegisterBool("Options.Mesh.Normals", gDebugMeshOptions.RenderNormals);
	RegisterRangedFloat("Options.Mesh.NormalScale", gDebugMeshOptions.NormalScale, 0.1f, 10.0f);

	RegisterBool("Options.Mesh.HideGeom", gDebugMeshOptions.HideGeom);
	#endif

	#ifdef LIGHT_DEBUG
	RegisterBool("Options.Light.RenderMarkers", gDebugLightOptions.RenderMarkers);
	#endif

	#ifdef SCENE_DEBUG
	RegisterBool("Options.Scene.RenderBounds", gDebugSceneOptions.RenderBounds);
	RegisterBool("Options.Scene.RenderNames", gDebugSceneOptions.RenderNames);
	RegisterBool("Options.Scene.RenderLocators", gDebugSceneOptions.RenderLocators);
	RegisterBool("Options.Scene.RenderAtMax", gDebugSceneOptions.RenderAtMax);
	RegisterBool("Options.Scene.LogVisibilityStats", gDebugSceneOptions.LogVisibilityStats);
	RegisterBool("Options.Scene.SceneObjectVisibleTweak", gDebugSceneOptions.SceneObjectVisibleTweak);
	#endif
}
