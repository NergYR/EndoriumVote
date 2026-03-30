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
          {(electionsQuery.data?.elections ?? []).map((election) => (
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
          ))}
        </div>
      </Panel>
    </section>
  );
}
