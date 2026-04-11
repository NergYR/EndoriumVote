#!/usr/bin/env bash

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
FRONTEND_DIR="$ROOT_DIR/frontend"
BACKEND_DIR="$ROOT_DIR/backend"

TARGET="${1:-all}"

build_frontend() {
  echo "==> Compilation du frontend"
  cd "$FRONTEND_DIR"

  if [[ ! -d node_modules ]]; then
    echo "Installation des dependances frontend..."
    npm install
  fi

  npm run build
}

build_backend() {
  echo "==> Compilation du backend"
  cd "$BACKEND_DIR"
  cmake -S . -B build
  cmake --build build
}

case "$TARGET" in
  all)
    build_frontend
    build_backend
    ;;
  frontend)
    build_frontend
    ;;
  backend)
    build_backend
    ;;
  *)
    echo "Usage: ./build.sh [all|frontend|backend]"
    exit 1
    ;;
esac

echo "==> Compilation terminee"

# Push un tag de build avec version incrémentée
echo "==> Création et push du tag de build"
cd "$ROOT_DIR"

# Lire le numéro de build actuel
if [[ -f VERSION ]]; then
  BUILD_NUM=$(cat VERSION)
else
  BUILD_NUM=0
fi

# Incrémenter le numéro
BUILD_NUM=$((BUILD_NUM + 1))

# Créer le tag
BUILD_TAG="v0.0.$BUILD_NUM"

# Sauvegarder le nouveau numéro
echo "$BUILD_NUM" > VERSION

# Pousser le tag
git add .
git commit -m "$BUILD_TAG"
git tag "$BUILD_TAG"
git push origin "$BUILD_TAG"
echo "✓ Tag $BUILD_TAG créé et pushé (build #$BUILD_NUM)"
