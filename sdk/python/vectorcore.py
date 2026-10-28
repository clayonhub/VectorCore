"""Synchronous VectorCore client."""
from typing import Any, TypedDict, Literal, NotRequired
from urllib.parse import quote
import httpx


class Record(TypedDict):
    id: str
    vector: list[float]
    metadata: NotRequired[dict[str, Any]]


class Hit(TypedDict):
    id: str
    score: float
    metadata: dict[str, Any]


class VectorError(Exception):
    def __init__(self, status: int, detail: str):
        self.status = status
        super().__init__(detail)


def path(name: str) -> str:
    if not name or name in (".", ".."):
        raise ValueError("invalid name")
    return "/collections/" + quote(name, safe="")


class VectorCore:
    def __init__(self, url: str, api_key: str, timeout: float = 25):
        self.http = httpx.Client(base_url=url, timeout=timeout,
                                 headers={"Authorization": "Bearer " + api_key})

    def close(self) -> None:
        self.http.close()

    def _call(self, method: str, endpoint: str, **kwargs: Any) -> Any:
        try:
            r = self.http.request(method, endpoint, **kwargs)
        except httpx.RequestError as exc:
            raise VectorError(0, str(exc)) from exc
        if not r.is_success:
            raise VectorError(r.status_code, r.text)
        return r.json()

    def create_collection(self, name: str, dimension: int, metric: Literal["cosine","dot","euclidean"]="cosine", **config: Any) -> None:
        self._call("POST", "/collections", json=dict(name=name, dimension=dimension, metric=metric, **config))

    def upsert(self, collection: str, id: str, vector: list[float], metadata: dict[str, Any] | None=None) -> None:
        self._call("POST", path(collection)+"/vectors", json=Record(id=id, vector=vector, metadata=metadata or {}))

    def batch_upsert(self, collection: str, records: list[Record]) -> None:
        self._call("POST", path(collection)+"/batch", json={"records":records})

    def get(self, collection: str, id: str) -> Record:
        return self._call("GET", path(collection)+"/vectors/"+quote(id,safe=""))

    def delete(self, collection: str, id: str) -> None:
        self._call("DELETE", path(collection)+"/vectors/"+quote(id,safe=""))

    def delete_collection(self, collection: str) -> None:
        self._call("DELETE", path(collection))

    def search(self, collection: str, vector: list[float], top_k: int=5, mode: Literal["exact","hnsw"]="exact", ef_search: int=64) -> list[Hit]:
        return self._call("POST", path(collection)+"/search",json=dict(vector=vector,top_k=top_k,mode=mode,ef_search=ef_search))["results"]
