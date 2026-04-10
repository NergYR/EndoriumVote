import { useState } from "react";
import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { Link } from "react-router-dom";
import { api } from "../api";
import { useAuth } from "../auth";
import type { ElectionStatus } from "../types";

type ElectionAction = "open" | "close" | "archive";

function statusLabel(status: ElectionStatus) {
  switch (status) {
    case "draft":
      return "Brouillon";
    case "scheduled":
      return "Planifié";
    case "open":
      return "Ouvert";
    case "closed":
      return "Clôturé";
    case "archived":
      return "Archivé";
  }
}

function availableActions(status: ElectionStatus): ElectionAction[] {
  switch (status) {
    case "draft":
    case "scheduled":
      return ["open", "archive"];
    case "open":
      return ["close"];
    case "closed":
      return ["open", "archive"];
    case "archived":
      return [];
  }
}

export function ElectionsPage() {
  const { accessToken } = useAuth();
  const queryClient = useQueryClient();
  const [query, setQuery] = useState("");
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

  const pendingTransitionId = transitionMutation.variables?.electionId;
  const filteredElections = (electionsQuery.data?.elections ?? []).filter((election) => {
    const haystack = `${election.name} ${election.description ?? ""} ${statusLabel(election.status)}`.toLowerCase();
    return haystack.includes(query.toLowerCase());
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
      {transitionMutation.isError && (
        <div className="form-error">
          {transitionMutation.error instanceof Error ? transitionMutation.error.message : "Transition impossible."}
        </div>
      )}
      {deleteMutation.isError && (
        <div className="form-error">
          {deleteMutation.error instanceof Error ? deleteMutation.error.message : "Suppression impossible."}
        </div>
      )}
      <label>
        Rechercher
        <input value={query} onChange={(event) => setQuery(event.target.value)} placeholder="Nom, description, statut..." />
      </label>
      <div className="stack">
        {filteredElections.length === 0 ? (
          <div className="empty-state">
            <strong>Aucun scrutin enregistré</strong>
            <p>Créez un premier vote pour commencer à structurer les catégories, les participants et les liens publics.</p>
          </div>
        ) : (
          filteredElections.map((election) => (
            <article className="election-card" key={election.id}>
              <div className="election-meta">
                <span className={`status-pill status-${election.status}`}>{statusLabel(election.status)}</span>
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
                {availableActions(election.status).includes("open") && (
                  <button
                    className="ghost-button"
                    disabled={transitionMutation.isPending && pendingTransitionId === election.id}
                    onClick={() => void transitionMutation.mutateAsync({ electionId: election.id, action: "open" })}
                  >
                    Ouvrir
                  </button>
                )}
                {availableActions(election.status).includes("close") && (
                  <button
                    className="ghost-button"
                    disabled={transitionMutation.isPending && pendingTransitionId === election.id}
                    onClick={() => void transitionMutation.mutateAsync({ electionId: election.id, action: "close" })}
                  >
                    Clôturer
                  </button>
                )}
                {availableActions(election.status).includes("archive") && (
                  <button
                    className="ghost-button"
                    disabled={transitionMutation.isPending && pendingTransitionId === election.id}
                    onClick={() => void transitionMutation.mutateAsync({ electionId: election.id, action: "archive" })}
                  >
                    Archiver
                  </button>
                )}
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
          ))
        )}
      </div>
    </section>
  );
}
