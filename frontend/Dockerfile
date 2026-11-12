FROM node:22-alpine AS build
WORKDIR /app
COPY frontend/package*.json .
RUN npm ci
COPY frontend .
COPY ARCHITECTURE.md VECTORCORE_HANDBOOK.md docs/openapi.json public/
ARG VITE_API=http://localhost:8080
RUN npm run build
FROM nginxinc/nginx-unprivileged:stable-alpine
COPY --from=build /app/dist /usr/share/nginx/html
COPY frontend/default.conf /etc/nginx/conf.d/default.conf
USER 101
