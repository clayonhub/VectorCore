FROM python:3.12-slim AS build
RUN pip install --no-cache-dir --target=/packages fastapi==0.116.1 uvicorn==0.35.0 onnxruntime==1.22.1 tokenizers==0.21.4 numpy==2.2.6
WORKDIR /app
COPY download.py .
RUN python download.py
FROM python:3.12-slim
RUN apt-get update && apt-get install -y --no-install-recommends libgomp1
COPY --from=build /packages /usr/local/lib/python3.12/site-packages
WORKDIR /app
COPY --from=build /app .
COPY service.py .
USER 10001
CMD ["python","-m","uvicorn","service:app","--host","0.0.0.0","--limit-concurrency","8"]
