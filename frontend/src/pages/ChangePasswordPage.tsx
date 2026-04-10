import { useState } from "react";
import { useNavigate } from "react-router-dom";
import { useAuth } from "../auth";

export function ChangePasswordPage() {
  const navigate = useNavigate();
  const { changePassword, user, logout } = useAuth();
  const [currentPassword, setCurrentPassword] = useState("");
  const [newPassword, setNewPassword] = useState("");
  const [confirmPassword, setConfirmPassword] = useState("");
  const [error, setError] = useState<string | null>(null);
  const [saving, setSaving] = useState(false);

  return (
    <div className="auth-page">
      <div className="hero-card">
        <div className="hero-copy">
          <div className="eyebrow">Sécurité du compte</div>
          <h1>Le mot de passe initial doit être remplacé avant de continuer.</h1>
          <p>
            Cette étape protège l’accès administrateur et empêche qu’un mot de passe d’amorçage reste actif
            sur la plateforme.
          </p>
          <div className="hero-note">
            Compte concerné: <strong>{user?.email}</strong>
          </div>
        </div>
        <form
          className="login-card stack"
          onSubmit={async (event) => {
            event.preventDefault();
            if (newPassword !== confirmPassword) {
              setError("La confirmation du mot de passe ne correspond pas.");
              return;
            }
            try {
              setSaving(true);
              setError(null);
              await changePassword(currentPassword, newPassword);
              navigate("/admin", { replace: true });
            } catch (err) {
              setError(err instanceof Error ? err.message : "Impossible de changer le mot de passe.");
            } finally {
              setSaving(false);
            }
          }}
        >
          <h2>Changer le mot de passe</h2>
          <label>
            Mot de passe actuel
            <input
              type="password"
              value={currentPassword}
              onChange={(event) => setCurrentPassword(event.target.value)}
            />
          </label>
          <label>
            Nouveau mot de passe
            <input
              type="password"
              value={newPassword}
              onChange={(event) => setNewPassword(event.target.value)}
            />
          </label>
          <label>
            Confirmer le nouveau mot de passe
            <input
              type="password"
              value={confirmPassword}
              onChange={(event) => setConfirmPassword(event.target.value)}
            />
          </label>
          {error && <div className="form-error">{error}</div>}
          <button className="primary-button" type="submit" disabled={saving}>
            {saving ? "Mise à jour..." : "Enregistrer le nouveau mot de passe"}
          </button>
          <button className="ghost-button" type="button" onClick={() => void logout()}>
            Se déconnecter
          </button>
        </form>
      </div>
    </div>
  );
}
