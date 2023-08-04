Pass system

classes implementing a pass derive Pass

- implement GatherPassSetup() to specify their inputs and outputs
  this is done by name, to make it as easy as possible to separate

- these are generally broken down into 'SubPass'es, which reflects
  something more usable and logically grouped, eg.
	- a scene renderer pass with opaque, light, transparent passes
	- an ssao algorithm with multiple passes

- where the input is simply 'the previous one in the chain'
  we can specify an input of AttachmentNameSource or AttachmentNameLastEnabled

- we gather all of the Passes we are given together and run the lot

- we will generate a number of RenderPass (engine level implementation),
  Material and Pipelines

- the chain definition allows vulkan implementation to build passes
  with input and outuput attachments and automatically transition their
  layouts (at time of writing: this isn't very flexible when we have really dynamic elements)

- there is basic level of dynamicness; being able to switch things on and off.
  in this cases we want to do the minimum amount of work per frame to update the chain.

TODO: RENAME THIS FOLDER FROM PASS/ TO GRAPH/ - that can happen after
