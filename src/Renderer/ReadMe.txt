- Camera:		
	any non-critical camera control (so, input)

- DebugUtil:
	debugging features. it's more convenient for these to use GenericMaterial
	so these can't go in RenderAPI/

- Feature:		
	legacy features awaiting re-implementation, or just not removed yet

- Landscape:	
	collection of objects relevant to landscape rendering demo.
	note that this contains SceneObject derived classes outside of that folder.

- Loader:		
	various loaders, all of which create Meshes contained inside SceneObjects.
	the *Loader.cpp is always the entry point.

- Material:
	derives MaterialSetup using a flexible, but standard, setup of material slots
	and constant buffers. suitable for SimpleVertex/SimplePixel.hlsl

- Mesh:
	a mesh uses a single Material.
	skinned animation (of a Mesh) also implemented here.

- PostProcess:	
	not a great name, these are essentially classes containing groups of passes to render.
	each class is derived from Core/PostProcess/PostProcess.h

- Resources:
	(slightly foggy here) essentially part of Scene? handles instancing?

- Scene:
	scene management; a hierarchy of SceneObjects.
	we update them all.
	they can exist in multiple SceneRenderPasses
	they are rendered by a SceneRenderer (derived implementations include culling,
	intention was to add octree culling here)

- SceneObject:
	baseclass for an object in a scene and derived classes

- View:
	a View is used to render a Scene with from Camera with ViewLighting.
	this is a support class used by (the confusingly named) ScenePostProcess
	(tbh: largely exists for ReflectionView now)
