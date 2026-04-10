import { useQuery } from "@tanstack/react-query";
import { Link } from "react-router-dom";
import { api } from "../api";
import { useAuth } from "../auth";
import { Panel, StatCard } from "../components/Panel";

export function AdminDashboard() {
  const { accessToken } = useAuth();
  const usersQuery = useQuery({
    queryKey: ["users"],
    queryFn: () => api.listUsers(accessToken!)
  });
  const groupsQuery = useQuery({
    queryKey: ["groups"],
    queryFn: () => api.listGroups(accessToken!)
  });
  const electionsQuery = useQuery({
    queryKey: ["elections"],
    queryFn: () => api.listElections(accessToken!)
  });

  const elections = electionsQuery.data?.elections ?? [];

  return (
    <section className="page-grid">
      <div className="hero-banner">
        <div>
          <div className="eyebrow">Vue d’ensemble</div>
          <h2>Pilotez vos scrutins, vos accès et vos publications depuis un cockpit unique.</h2>
        </div>
        <Link className="primary-button" to="/admin/elections/new">
          Créer un scrutin
        </Link>
      </div>
      <div className="stats-grid">
        <StatCard title="Utilisateurs" value={String(usersQuery.data?.users.length ?? 0)} />
        <StatCard title="Groupes" value={String(groupsQuery.data?.groups.length ?? 0)} />
        <StatCard title="Votes" value={String(elections.length)} />
        <StatCard
          title="En cours"
          value={String(elections.filter((election) => election.status === "open").length)}
        />
      </div>
      <Panel title="Actions rapides">
        <div className="row-actions">
          <Link className="secondary-button" to="/admin/users">
            Créer des utilisateurs
          </Link>
          <Link className="secondary-button" to="/admin/groups">
            Gérer les groupes
          </Link>
          <Link className="primary-button" to="/admin/elections/new">
            Créer un scrutin
          </Link>
          <Link className="secondary-button" to="/admin/elections">
            Gérer les scrutins
          </Link>
        </div>
      </Panel>
      <Panel title="Votes récents">
        <div className="stack">
          {elections.length === 0 ? (
            <div className="empty-state">
              <strong>Aucun scrutin pour le moment</strong>
              <p>Créez votre premier vote pour démarrer la plateforme et organiser les participants.</p>
            </div>
          ) : (
            elections.map((election) => (
              <article className="list-row" key={election.id}>
                <div>
                  <strong>{election.name}</strong>
                  <p>{election.description || "Aucune description"}</p>
                </div>
                <span className={`status-pill status-${election.status}`}>{election.status}</span>
              </article>
            ))
          )}
        </div>
      </Panel>
    </section>
  );
}
