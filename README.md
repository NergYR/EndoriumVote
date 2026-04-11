# Endorium Vote

Plateforme de vote MVP en deux applications :

- `frontend/` : Vite + React + TypeScript
- `backend/` : API REST C++ avec Drogon

## Compte initial

Le backend crée uniquement un compte d'amorçage :

- `superadmin@endorium.dev` / `ChangeMe123!`

## Démarrage attendu

## Compilation rapide

Depuis la racine du projet :

```bash
./build.sh
```

Options disponibles :

- `./build.sh` ou `./build.sh all` : compile frontend + backend
- `./build.sh frontend` : compile uniquement le frontend
- `./build.sh backend` : compile uniquement le backend

### Frontend

```bash
cd frontend
npm install
npm run dev
```

### Backend

Le backend attend Drogon et SQLite3 disponibles dans l'environnement CMake.

```bash
cd backend
cmake -S . -B build
cmake --build build
./build/endorium-vote-backend
```

## Notes plateforme

- L'authentification utilise des access/refresh tokens opaques stockés en mémoire pour garder le projet localement exécutable sans dépendance JWT additionnelle.
- Le backend démarre désormais sans données de démonstration autres que le `super_admin` initial.
- Les uploads sont stockés localement sous `backend/storage/uploads/`.

## Release Docker

La publication Docker Hub s'effectue sur un push de tag GitHub `v*`, par exemple `v1.0.0` ou `v0.1.0-rc1`.

Secrets GitHub requis pour le workflow de release :

- `DOCKERHUB_USERNAME`
- `DOCKERHUB_TOKEN`

Tags publiés :

- `v1.0.0` est publié tel quel sous `endoriumvote/endorium-vote:v1.0.0`
- `v1.0.0` publie aussi `endoriumvote/endorium-vote:1.0.0`
- `latest` n'est publié que pour les tags stables sans suffixe pré-release

Commande de release :

```bash
git tag v1.0.0
git push origin v1.0.0
```

Exemple d'exécution du conteneur :

```bash
docker run -p 8080:8080 -v endoriumvote-data:/app/storage endoriumvote/endorium-vote:v1.0.0
```

Contrats du conteneur :

- Port HTTP exposé : `8080`
- Frontend statique servi depuis `/app/public`
- Données runtime persistantes dans `/app/storage`
