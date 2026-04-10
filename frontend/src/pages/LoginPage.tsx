import { useState } from "react";
import { Navigate, useLocation, useNavigate } from "react-router-dom";
import { useAuth } from "../auth";

function defaultTargetForUser(role: "super_admin" | "vote_admin" | "voter") {
  return role === "voter" ? "/my" : "/admin";
}

export function LoginPage() {
  const navigate = useNavigate();
  const location = useLocation();
  const { login, user } = useAuth();
  const [email, setEmail] = useState("");
  const [password, setPassword] = useState("");
  const [error, setError] = useState<string | null>(null);

  if (user) {
    return <Navigate to={defaultTargetForUser(user.role)} replace />;
  }

  const target = (location.state as { from?: string } | null)?.from;

  return (
    <div className="auth-page">
      <div className="hero-card">
        <div className="hero-copy">
          <div className="eyebrow">Endorium Vote</div>
          <h1>Administrez vos scrutins, vos accès et vos publications depuis une seule plateforme.</h1>
          <p>
            La plateforme centralise les utilisateurs, les groupes, les votes, les ouvertures de scrutin
            et les résultats publics avec une interface plus claire et plus solide.
          </p>
          <div className="hero-note">Connectez-vous avec le compte qui vous a été attribué par votre administrateur.</div>
        </div>
        <form
          className="login-card stack"
          onSubmit={async (event) => {
            event.preventDefault();
            try {
              setError(null);
              await login(email, password);
              navigate(target ?? "/admin", { replace: true });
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
        </form>
      </div>
    </div>
  );
}
