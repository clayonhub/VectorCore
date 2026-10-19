from urllib.request import urlretrieve
from pathlib import Path
revision = "1110a243fdf4706b3f48f1d95db1a4f5529b4d41"
if __name__ == "__main__":
    for file in ("tokenizer.json", "onnx/model.onnx"):
        urlretrieve(f"https://huggingface.co/sentence-transformers/all-MiniLM-L6-v2/resolve/{revision}/{file}",Path(file).name)
