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

Le backend attend Drogon et PostgreSQL disponibles dans l'environnement CMake.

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
