"""Makes the small, quick file of NVIDIA's MotionBricks for the processor out of mmm_v6_soma_fp32.onnx.
usage: python make_small.py mmm_v6_soma_fp32.onnx mmm_v6_soma_int8.onnx      needs: pip install onnx onnxruntime numpy sympy
1. One question at a time, so everything that only works out sizes goes. 2. The large matrices are kept as 8 bit whole numbers.
Those that the movement is sensitive to (linear1 of some layers) stay as they are.
One thread of a 2.1 GHz Xeon: 50 ms instead of 115. Joints are 1.7 cm elsewhere on average; noise of 2 mm in the question moves them by 1.1 cm."""
import os, re, sys, tempfile
import numpy as np, onnx, onnxruntime as ort
from onnx import numpy_helper as nh, helper
from onnxruntime.quantization import quantize_dynamic, QuantType
source, target = sys.argv[1:3]
FINE = {*range(4), *range(8, 16)} # layers of the large transformer whose linear1 stays
folder = tempfile.TemporaryDirectory(); work = folder.name; one, flat = work + "/one.onnx", work + "/flat.onnx"
model = onnx.load(source); graph = model.graph; held = {i.name: i for i in graph.initializer}
for put in graph.input: put.type.tensor_type.shape.dim[0].dim_value = 1
nodes = []
for node in graph.node:
    a = {x.name: helper.get_attribute_value(x) for x in node.attribute}
    if node.op_type == "Gemm" and node.input[1] in held and a.get("transB", 0) == 1 and not a.get("transA", 0) and a.get("alpha", 1) == 1 and a.get("beta", 1) == 1:
        w = node.name + "_turned"; graph.initializer.append(nh.from_array(nh.to_array(held[node.input[1]]).T.copy(), w))
        nodes += [helper.make_node("MatMul", [node.input[0], w], [node.output[0] + "_mm"], node.name + "_mm"), helper.make_node("Add", [node.output[0] + "_mm", node.input[2]], [node.output[0]], node.name + "_add")]
    else: nodes.append(node)
del graph.node[:]; graph.node.extend(nodes)
used = {i for n in graph.node for i in n.input}; keep = [i for i in graph.initializer if i.name in used]; del graph.initializer[:]; graph.initializer.extend(keep)
onnx.save(model, one)
options = ort.SessionOptions(); options.graph_optimization_level = ort.GraphOptimizationLevel.ORT_ENABLE_BASIC; options.optimized_model_filepath = flat
ort.InferenceSession(one, options, providers=["CPUExecutionProvider"], disabled_optimizers=["MatMulAddFusion"])
graph = onnx.load(flat).graph; held = {i.name for i in graph.initializer}
def small(name):
    layer = re.search(r"transformer_model/layers\.(\d+)/", name)
    return layer and ("linear1" not in name or "/_shared" in name or ("/_transformer_model" in name and int(layer[1]) not in FINE))
pick = [n.name for n in graph.node if n.op_type == "MatMul" and n.input[1] in held and small(n.name)]
quantize_dynamic(flat, target, op_types_to_quantize=["MatMul"], nodes_to_quantize=pick, per_channel=True, weight_type=QuantType.QInt8)
done = onnx.load(target); own = [o for o in done.opset_import if o.domain == ""]; used = {n.domain for n in done.graph.node}
del done.opset_import[:]; done.opset_import.extend(own); onnx.save(done, target)
print(len(pick), "matrices small,", len(graph.node), "nodes,", os.path.getsize(target), "bytes, domains", used)
