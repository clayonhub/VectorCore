import numpy as np
import onnxruntime as ort
from fastapi import FastAPI
from pydantic import BaseModel, Field
from typing import Annotated
from tokenizers import Tokenizer
from download import revision

app = FastAPI()
model = "all-MiniLM-L6-v2@" + revision
tok = Tokenizer.from_file("tokenizer.json")
tok.enable_padding()
tok.enable_truncation(max_length=256)
opts = ort.SessionOptions()
opts.intra_op_num_threads = 2
session = ort.InferenceSession("model.onnx", opts, providers=["CPUExecutionProvider"])

class Batch(BaseModel):
    texts: list[Annotated[str, Field(min_length=1,max_length=2000,pattern=r"\S")]] = Field(min_length=1,max_length=16)

@app.get("/health")
def health():
    return {"model":model,"dimension":384}

@app.post("/embed")
def embed(batch: Batch):
    rows = tok.encode_batch(batch.texts)
    mask = np.array([x.attention_mask for x in rows], dtype=np.int64)
    inputs = {"input_ids":np.array([x.ids for x in rows],dtype=np.int64),
              "attention_mask":mask,"token_type_ids":np.zeros_like(mask)}
    states = session.run(None,inputs)[0]
    pooled = (states * mask[:,:,None]).sum(axis=1) / mask.sum(axis=1,keepdims=True)
    vectors = pooled / np.maximum(np.linalg.norm(pooled,axis=1,keepdims=True),1e-12)
    return {**health(),"vectors":vectors.tolist()}
