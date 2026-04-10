import { useQuery } from "@tanstack/react-query";
import { Link } from "react-router-dom";
import { api } from "../api";
import { useAuth } from "../auth";
import { Panel } from "../components/Panel";

export function MyElectionsPage() {
  const { accessToken } = useAuth();
  const electionsQuery = useQuery({
    queryKey: ["my-elections"],
    queryFn: () => api.listMyElections(accessToken!)
  });

  return (
    <section className="page-grid">
      <Panel title="Mes votes">
        <div className="stack">
          {(electionsQuery.data?.elections ?? []).length === 0 ? (
            <div className="empty-state">
              <strong>Aucun vote disponible pour le moment</strong>
              <p>Vous verrez ici les scrutins qui vous sont attribués dès qu’un administrateur les publiera.</p>
            </div>
          ) : (
            (electionsQuery.data?.elections ?? []).map((election) => (
              <article className="election-card" key={election.id}>
                <div>
                  <div className="eyebrow">Scrutin</div>
                  <h3>{election.name}</h3>
                  <p>{election.description || "Aucune description"}</p>
                </div>
                <div className="row-actions">
                  <Link className="primary-button" to={`/vote/${election.voteLinkSlug}`}>
                    Accéder au vote
                  </Link>
                </div>
              </article>
            ))
          )}
        </div>
      </Panel>
    </section>
  );
}
