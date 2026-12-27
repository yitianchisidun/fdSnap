"""Build-time only. Extract weights as data without importing the downloaded package."""
from hashlib import sha256
from io import BytesIO
from pathlib import Path
from urllib.request import urlopen
from zipfile import ZipFile

import onnx

url = "https://files.pythonhosted.org/packages/ba/12/1e5497183bdbe782dbb91bad1d0d2297dba4d2831b2652657f7517bfc6df/rapidocr_onnxruntime-1.4.4-py3-none-any.whl"
wheel_digest = "971d7d5f223a7a808662229df1ef69893809d8457d834e6373d3854bc1782cbf"
source_digest = "48fc40f24f6d2a207a2b1091d3437eb3cc3eb6b676dc3ef9c37384005483683b"
output_digest = "81f1d266b266b64f31462a62a975f611fa1d1c9332c24344f8e50cfe39cef188"


def checked(data, expected):
    if sha256(data).hexdigest() != expected:
        raise ValueError("Unexpected file digest")
    return data


def convert(data):
    # The inbox runtime on older Windows 10 builds needs opset 10 / IR 5.
    # Translate the Clip bounds to attributes, preserving all learned weights.
    src = onnx.load_model_from_string(data)
    src.ir_version = 5
    src.opset_import[0].version = 10
    nodes = {n.output[0]: n for n in src.graph.node}
    for node in src.graph.node:
        if node.op_type == "Clip":
            for key, name in zip(("min", "max"), node.input[1:]):
                params = nodes[name]
                if params.op_type != "Constant":
                    raise ValueError("Unsupported dynamic clipping")
                value = onnx.numpy_helper.to_array(params.attribute[0].t).item()
                node.attribute.append(onnx.helper.make_attribute(key, float(value)))
            del node.input[1:]
    used = {i for node in src.graph.node for i in node.input}
    for node in list(src.graph.node):
        if node.op_type == "Constant" and node.output[0] not in used:
            src.graph.node.remove(node)
    onnx.checker.check_model(src, full_check=True)
    return checked(src.SerializeToString(), output_digest)


if __name__ == "__main__":
    with urlopen(url, timeout=60) as response:
        wheel = checked(response.read(16000000), wheel_digest)
    with ZipFile(BytesIO(wheel)) as archive:
        source = checked(archive.read("rapidocr_onnxruntime/models/ch_PP-OCRv4_rec_infer.onnx"), source_digest)
    out = Path(__file__).resolve().parent / "lines.onnx"
    out.write_bytes(convert(source))
    print("Verified offline recognition weights")
