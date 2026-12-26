# syntax=docker/dockerfile:1

# ---- 1. build the React app ------------------------------------------------
FROM node:24-slim AS web
WORKDIR /src
COPY package.json package-lock.json ./
RUN npm ci
COPY index.html tsconfig*.json vite.config.ts ./
COPY public ./public
COPY src ./src
RUN npm run build

# ---- 2. build the C server -------------------------------------------------
FROM debian:trixie-slim AS server
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      build-essential pkg-config \
      libsqlite3-dev libsodium-dev libcjson-dev libcivetweb-dev \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src/server
COPY server/ ./
RUN make \
 # collect the shared libraries the binary needs, except the C runtime that the final image already has
 && mkdir -p /out/lib \
 && ldd blog-server | awk '/=> \//{print $3}' \
      | grep -Ev '/(libc|libm|libdl|libpthread|librt|libgcc_s)\.so' \
      | xargs -r -I{} cp -L {} /out/lib/

# ---- 3. runtime image ------------------------------------------------------
FROM debian:trixie-slim
COPY --from=server /out/lib/ /usr/local/lib/
RUN ldconfig \
 && useradd --system --uid 10001 --no-create-home --shell /usr/sbin/nologin app \
 && mkdir -p /app /data \
 && chown app:app /data

WORKDIR /app
COPY --from=server /src/server/blog-server ./blog-server
COPY --from=web /src/dist ./dist

# The database lives on a volume so it survives container replacement.
ENV BIND=0.0.0.0 \
    PORT=8080 \
    DB_PATH=/data/blog.db \
    STATIC_DIR=/app/dist
# At runtime also set ADMIN_USER and ADMIN_PASS (first start only) and, behind a
# reverse proxy that you control, TRUST_PROXY=1. Do not bake credentials into the image.

VOLUME /data
EXPOSE 8080
USER app
CMD ["./blog-server"]
