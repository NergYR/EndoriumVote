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

  const data = voteQuery.data;
  if (!data) {
    return <div className="center-panel">Vote introuvable.</div>;
  }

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
              </div>
              <div className="nominee-grid">
                {category.nominees.map((nominee) => (
                  <label className="nominee-card" key={nominee.id}>
                    <input
                      checked={selections[category.id] === nominee.id}
                      disabled={data.alreadySubmitted}
                      name={category.id}
                      onChange={() =>
                        setSelections((current) => ({
                          ...current,
                          [category.id]: nominee.id
                        }))
                      }
                      type="radio"
                    />
                    {nominee.imageUrl && (
                      <img src={nominee.imageUrl} alt={nominee.name} className="nominee-image" />
                    )}
                    <strong>{nominee.name}</strong>
                    <span>{nominee.description || "Nominé"}</span>
                  </label>
                ))}
              </div>
            </div>
          ))}
        </div>
        {!data.alreadySubmitted && (
          <div className="row-actions">
            <button className="primary-button" onClick={() => void submitMutation.mutateAsync()}>
              Soumettre définitivement
            </button>
          </div>
        )}
      </Panel>
    </section>
  );
}
