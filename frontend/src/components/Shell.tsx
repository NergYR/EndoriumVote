import { Link, Navigate, Outlet, useLocation } from "react-router-dom";
import { useAuth } from "../auth";
import { useTheme } from "../theme";
import type { Role } from "../types";

function requiresPasswordChange(role: Role) {
  return role === "super_admin" || role === "vote_admin";
}

function roleLabel(role: Role) {
  switch (role) {
    case "super_admin":
      return "Super admin";
    case "vote_admin":
      return "Admin de vote";
    case "voter":
      return "Votant";
  }
}

export function ProtectedRoute({ roles }: { roles?: Role[] }) {
  const { user, loading } = useAuth();
  const location = useLocation();

  if (loading) {
    return <div className="center-panel">Chargement de la session…</div>;
  }

  if (!user) {
    return <Navigate to="/login" replace state={{ from: location.pathname }} />;
  }

  if (requiresPasswordChange(user.role) && user.mustChangePassword && location.pathname !== "/change-password") {
    return <Navigate to="/change-password" replace />;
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
          <h1>Vote Platform</h1>
          <p>Pilotez vos scrutins, vos équipes et vos publications avec un back-office plus net.</p>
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
          <div className="topbar-account">
            <div className="eyebrow topbar-kicker">Compte connecté</div>
            <strong className="topbar-name">{roleLabel(user.role)}</strong>
          </div>
        </header>
        <Outlet />
      </main>
    </div>
  );
}
