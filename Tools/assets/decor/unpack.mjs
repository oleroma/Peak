// Unpacks a .glb whose vertices are compressed with meshopt, which Blender's module cannot read.
//   npm install @gltf-transform/core @gltf-transform/extensions @gltf-transform/functions meshoptimizer
//   node unpack.mjs packed.glb plain.glb
import { createRequire } from "node:module";
import path from "node:path";
import process from "node:process";
import { pathToFileURL } from "node:url";

// The packages may lie beside the working directory or where PEAK_NODE says.
const require = createRequire(path.join(process.env.PEAK_NODE ?? process.cwd(), "package.json"));
const load = async (name) => import(pathToFileURL(require.resolve(name)).href);
const { NodeIO } = await load("@gltf-transform/core");
const { ALL_EXTENSIONS } = await load("@gltf-transform/extensions");
const { dequantize } = await load("@gltf-transform/functions");
const { MeshoptDecoder } = await load("meshoptimizer");
await MeshoptDecoder.ready;
const io = new NodeIO().registerExtensions(ALL_EXTENSIONS).registerDependencies({ "meshopt.decoder": MeshoptDecoder });
const document = await io.read(process.argv[2]);
await document.transform(dequantize());
for (const extension of document.getRoot().listExtensionsUsed()) {
  if (extension.extensionName === "EXT_meshopt_compression") extension.dispose();
}
await io.write(process.argv[3], document);
