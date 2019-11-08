- Camera:		
	any non-critical camera control (so, input)

- Feature:		
	legacy

- Landscape:	
	collection of objects relevant to landscape rendering demo
	note that this contains SceneObject derived classes outside of that folder

- Loader:		
	various loaders, all of which feed into Mesh

- Material:
	derives MaterialSetup using a flexible, but standard setup of material slots
	and constant buffers, suitable for SimpleVertex/SimplePixel.hlsl

- Mesh:
	a mesh uses a single Material

- PostProcess:	
	not a great name, this is essentially classes containing groups of passes
	each class derived from Core/PostProcess/PostProcess.h

- Resources:
	(slightly foggy here) essentially part of Scene? handles instancing?

- Scene:
	scene management, hierarchy of SceneObjects which can exist in multiple SceneRenderPasses
	and rendered by a SceneRenderer (derived implementations include culling,
	intention was to add octree culling here)

- SceneObject:
	baseclass for an object in a scene and derived classes

- View:
	see header
