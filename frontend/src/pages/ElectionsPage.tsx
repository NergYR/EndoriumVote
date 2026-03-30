import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { Link } from "react-router-dom";
import { api } from "../api";
import { useAuth } from "../auth";

export function ElectionsPage() {
  const { accessToken } = useAuth();
  const queryClient = useQueryClient();
  const electionsQuery = useQuery({
    queryKey: ["elections"],
    queryFn: () => api.listElections(accessToken!)
  });

  const transitionMutation = useMutation({
    mutationFn: ({ electionId, action }: { electionId: string; action: "open" | "close" | "archive" }) =>
      api.transitionElection(accessToken!, electionId, action),
    onSuccess: () => void queryClient.invalidateQueries({ queryKey: ["elections"] })
  });
  const deleteMutation = useMutation({
    mutationFn: (electionId: string) => api.deleteElection(accessToken!, electionId),
    onSuccess: () => void queryClient.invalidateQueries({ queryKey: ["elections"] })
  });

  return (
    <section className="page-grid">
      <div className="hero-banner">
        <div>
          <div className="eyebrow">Administration des scrutins</div>
          <h2>Planifiez, ouvrez et publiez chaque vote depuis un espace unique.</h2>
        </div>
        <Link className="primary-button" to="/admin/elections/new">
          Créer un vote
        </Link>
      </div>
      <div className="stack">
        {(electionsQuery.data?.elections ?? []).map((election) => (
          <article className="election-card" key={election.id}>
            <div className="election-meta">
              <span className={`status-pill status-${election.status}`}>{election.status}</span>
              <h3>{election.name}</h3>
              <p>{election.description || "Aucune description"}</p>
            </div>
            <div className="tag-wrap">
              <span className="soft-tag">Vote: /vote/{election.voteLinkSlug}</span>
              <span className="soft-tag">Résultats: /results/{election.resultsLinkSlug}</span>
            </div>
            <div className="row-actions">
              <Link className="secondary-button" to={`/admin/elections/${election.id}`}>
                Éditer
              </Link>
              <button
                className="ghost-button"
                onClick={() => void transitionMutation.mutateAsync({ electionId: election.id, action: "open" })}
              >
                Ouvrir
              </button>
              <button
                className="ghost-button"
                onClick={() => void transitionMutation.mutateAsync({ electionId: election.id, action: "close" })}
              >
                Clôturer
              </button>
              <button
                className="ghost-button"
                onClick={() => void transitionMutation.mutateAsync({ electionId: election.id, action: "archive" })}
              >
                Archiver
              </button>
              <button
                className="danger-button"
                onClick={() => void deleteMutation.mutateAsync(election.id)}
                disabled={election.status === "open" || deleteMutation.isPending}
                title={election.status === "open" ? "Clôturez ou archivez d'abord ce vote" : ""}
              >
                Supprimer
              </button>
            </div>
          </article>
        ))}
      </div>
    </section>
  );
}
