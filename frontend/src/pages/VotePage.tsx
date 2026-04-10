import { useState } from "react";
import { useMutation, useQuery } from "@tanstack/react-query";
import { useNavigate, useParams } from "react-router-dom";
import { api } from "../api";
import { useAuth } from "../auth";
import { Panel } from "../components/Panel";

export function VotePage() {
  const { slug = "" } = useParams();
  const { accessToken } = useAuth();
  const navigate = useNavigate();
  const [selections, setSelections] = useState<Record<string, string>>({});
  const voteQuery = useQuery({
    queryKey: ["vote", slug],
    queryFn: () => api.getVote(accessToken!, slug)
  });
  const submitMutation = useMutation({
    mutationFn: () => api.submitVote(accessToken!, slug, selections),
    onSuccess: () => navigate("/my")
  });

  if (voteQuery.isLoading) {
    return <div className="center-panel">Chargement du bulletin…</div>;
  }

  if (voteQuery.isError) {
    return (
      <section className="page-grid">
        <Panel title="Accès au vote">
          <div className="form-error">
            {voteQuery.error instanceof Error ? voteQuery.error.message : "Impossible de charger ce vote."}
          </div>
        </Panel>
      </section>
    );
  }

  const data = voteQuery.data;
  if (!data) {
    return <div className="center-panel">Vote introuvable.</div>;
  }

  const completedCategories = data.election.categories.filter((category) => selections[category.id]).length;
  const allCategoriesSelected = completedCategories === data.election.categories.length;

  return (
    <section className="page-grid">
      <Panel title={data.election.name}>
        {data.election.imageUrl && (
          <div className="image-preview-frame">
            <img src={data.election.imageUrl} alt={data.election.name} className="banner-image" />
          </div>
        )}
        <p>{data.election.description}</p>
        {data.alreadySubmitted && <div className="success-banner">Votre vote a déjà été soumis.</div>}
        {!data.alreadySubmitted && (
          <div className="vote-progress">
            <strong>
              {completedCategories}/{data.election.categories.length} catégories complétées
            </strong>
            <span>Sélectionnez un nominé par catégorie avant l’envoi définitif.</span>
          </div>
        )}
        <div className="stack">
          {data.election.categories.map((category) => (
            <div className="category-card" key={category.id}>
              <div className="category-header">
                <div>
                  {category.imageUrl && (
                    <img src={category.imageUrl} alt={category.name} className="tiny-logo" />
                  )}
                  <h3>{category.name}</h3>
                  <p>{category.description || "Choisissez un nominé"}</p>
                </div>
                {!data.alreadySubmitted && (
                  <span className={selections[category.id] ? "status-pill status-open" : "soft-tag"}>
                    {selections[category.id] ? "Choix enregistré" : "Choix requis"}
                  </span>
                )}
              </div>
              <div className="nominee-grid">
                {category.nominees.map((nominee) => (
                  <button
                    className={selections[category.id] === nominee.id ? "nominee-card selected" : "nominee-card"}
                    key={nominee.id}
                    type="button"
                    disabled={data.alreadySubmitted}
                    onClick={() =>
                      setSelections((current) => ({
                        ...current,
                        [category.id]: nominee.id
                      }))
                    }
                  >
                    <input
                      checked={selections[category.id] === nominee.id}
                      disabled={data.alreadySubmitted}
                      name={category.id}
                      onChange={() => undefined}
                      type="radio"
                      tabIndex={-1}
                      aria-hidden="true"
                    />
                    {nominee.imageUrl && (
                      <img src={nominee.imageUrl} alt={nominee.name} className="nominee-image" />
                    )}
                    <div className="nominee-card-body">
                      <div className="nominee-card-head">
                        <strong>{nominee.name}</strong>
                        {selections[category.id] === nominee.id && <span className="nominee-badge">Sélectionné</span>}
                      </div>
                      <span>{nominee.description || "Nominé"}</span>
                    </div>
                  </button>
                ))}
              </div>
            </div>
          ))}
        </div>
        {!data.alreadySubmitted && (
          <div className="row-actions">
            <button
              className="primary-button"
              onClick={() => void submitMutation.mutateAsync()}
              disabled={submitMutation.isPending || !allCategoriesSelected}
            >
              Soumettre définitivement
            </button>
          </div>
        )}
        {submitMutation.isError && (
          <div className="form-error">
            {submitMutation.error instanceof Error ? submitMutation.error.message : "Impossible de soumettre le vote."}
          </div>
        )}
      </Panel>
    </section>
  );
}
