# Endorium Vote

Plateforme de vote MVP en deux applications :

- `frontend/` : Vite + React + TypeScript
- `backend/` : API REST C++ avec Drogon

## Comptes de démonstration

Le backend seed quelques comptes par défaut :

- `superadmin@endorium.dev` / `password123`
- `voteadmin@endorium.dev` / `password123`
- `voter@endorium.dev` / `password123`

## Démarrage attendu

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

## Notes MVP

- L'authentification utilise des access/refresh tokens opaques stockés en mémoire pour garder le projet localement exécutable sans dépendance JWT additionnelle.
- Le modèle de données et les contrats JSON suivent le plan validé et peuvent ensuite être branchés sur PostgreSQL.
- Les uploads sont stockés localement sous `backend/storage/uploads/`.
