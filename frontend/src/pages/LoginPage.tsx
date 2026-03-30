import { useState } from "react";
import { Navigate, useLocation, useNavigate } from "react-router-dom";
import { useAuth } from "../auth";

export function LoginPage() {
  const navigate = useNavigate();
  const location = useLocation();
  const { login, user } = useAuth();
  const [email, setEmail] = useState("superadmin@endorium.dev");
  const [password, setPassword] = useState("password123");
  const [error, setError] = useState<string | null>(null);

  if (user) {
    return <Navigate to="/admin" replace />;
  }

  const target = (location.state as { from?: string } | null)?.from ?? "/admin";

  return (
    <div className="auth-page">
      <div className="hero-card">
        <div className="hero-copy">
          <div className="eyebrow">MVP Endorium Vote</div>
          <h1>Admin, votez et publiez des résultats dans une interface fluide.</h1>
          <p>
            Le back-office gère les utilisateurs, les groupes, les scrutins, les catégories et les liens
            publics.
          </p>
        </div>
        <form
          className="login-card stack"
          onSubmit={async (event) => {
            event.preventDefault();
            try {
              setError(null);
              await login(email, password);
              navigate(target, { replace: true });
            } catch (err) {
              setError(err instanceof Error ? err.message : "Impossible de se connecter");
            }
          }}
        >
          <h2>Connexion</h2>
          <label>
            Email
            <input value={email} onChange={(event) => setEmail(event.target.value)} type="email" />
          </label>
          <label>
            Mot de passe
            <input
              value={password}
              onChange={(event) => setPassword(event.target.value)}
              type="password"
            />
          </label>
          {error && <div className="form-error">{error}</div>}
          <button className="primary-button" type="submit">
            Ouvrir la plateforme
          </button>
          <div className="helper-text">
            Démo: `superadmin@endorium.dev`, `voteadmin@endorium.dev`, `voter@endorium.dev`
          </div>
        </form>
      </div>
    </div>
  );
}
