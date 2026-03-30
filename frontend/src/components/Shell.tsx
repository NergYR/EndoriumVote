import { Link, Navigate, Outlet, useLocation } from "react-router-dom";
import { useAuth } from "../auth";
import { useTheme } from "../theme";
import type { Role } from "../types";

export function ProtectedRoute({ roles }: { roles?: Role[] }) {
  const { user, loading } = useAuth();
  const location = useLocation();

  if (loading) {
    return <div className="center-panel">Chargement de la session…</div>;
  }

  if (!user) {
    return <Navigate to="/login" replace state={{ from: location.pathname }} />;
  }

  if (roles && !roles.includes(user.role)) {
    return <Navigate to="/my" replace />;
  }

  return <ShellLayout />;
}

function ShellLayout() {
  const { user, logout } = useAuth();
  const { theme, toggleTheme } = useTheme();
  const location = useLocation();

  if (!user) {
    return <Outlet />;
  }

  const inAdmin = location.pathname.startsWith("/admin");

  return (
    <div className="app-shell">
      <aside className="sidebar">
        <div className="brand-block">
          <div className="brand-kicker">Endorium</div>
          <h1>Vote Studio</h1>
          <p>Créez, diffusez et publiez vos scrutins en quelques étapes.</p>
        </div>
        <nav className="nav-list">
          {(user.role === "super_admin" || user.role === "vote_admin") && (
            <>
              <Link className={inAdmin && location.pathname === "/admin" ? "nav-link active" : "nav-link"} to="/admin">
                Dashboard
              </Link>
              <Link
                className={location.pathname.startsWith("/admin/users") ? "nav-link active" : "nav-link"}
                to="/admin/users"
              >
                Utilisateurs
              </Link>
              <Link
                className={location.pathname.startsWith("/admin/groups") ? "nav-link active" : "nav-link"}
                to="/admin/groups"
              >
                Groupes
              </Link>
              <Link
                className={location.pathname.startsWith("/admin/elections") ? "nav-link active" : "nav-link"}
                to="/admin/elections"
              >
                Votes
              </Link>
            </>
          )}
          <Link className={location.pathname.startsWith("/my") ? "nav-link active" : "nav-link"} to="/my">
            Mes votes
          </Link>
        </nav>
        <div className="sidebar-footer">
          <button className="ghost-button" onClick={toggleTheme}>
            Mode {theme === "light" ? "sombre" : "clair"}
          </button>
          <button className="ghost-button" onClick={() => void logout()}>
            Déconnexion
          </button>
        </div>
      </aside>
      <main className="content-shell">
        <header className="topbar">
          <div>
            <div className="eyebrow">Compte connecté</div>
            <strong>{user.displayName}</strong>
          </div>
          <span className="role-chip">{user.role}</span>
        </header>
        <Outlet />
      </main>
    </div>
  );
}
