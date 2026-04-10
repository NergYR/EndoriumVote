import { useQuery } from "@tanstack/react-query";
import { useParams } from "react-router-dom";
import { api } from "../api";

export function PublicResultsPage() {
  const { slug = "" } = useParams();
  const resultsQuery = useQuery({
    queryKey: ["results", slug],
    queryFn: () => api.getResults(slug)
  });

  if (resultsQuery.isLoading) {
    return <div className="center-panel">Chargement des résultats…</div>;
  }

  if (resultsQuery.isError) {
    return (
      <div className="public-page">
        <div className="public-hero">
          <div className="eyebrow">Résultats publics</div>
          <h1>Accès indisponible</h1>
        </div>
        <div className="form-error">
          {resultsQuery.error instanceof Error ? resultsQuery.error.message : "Impossible de charger ces résultats."}
        </div>
      </div>
    );
  }

  const results = resultsQuery.data;
  if (!results) {
    return <div className="center-panel">Résultats introuvables.</div>;
  }

  return (
    <div className="public-page">
      <div className="public-hero">
        <div className="eyebrow">Résultats publics</div>
        <h1>{results.electionName}</h1>
      </div>
      {!results.visible ? (
        <div className="lock-banner">{results.reason ?? "Les résultats ne sont pas encore visibles."}</div>
      ) : (
        <div className="stack">
          {results.categories.map((category) => (
            <section className="results-card" key={category.categoryId}>
              <div className="results-header">
                <div>
                  {category.categoryImageUrl && (
                    <img src={category.categoryImageUrl} alt={category.categoryName} className="tiny-logo" />
                  )}
                  <h2>{category.categoryName}</h2>
                  <p>{category.totalVotes} vote(s)</p>
                </div>
              </div>
              <div className="stack">
                {category.nominees.map((nominee) => {
                  const percent = category.totalVotes
                    ? Math.round((nominee.votes / category.totalVotes) * 100)
                    : 0;
                  return (
                    <div className="results-row" key={nominee.nomineeId}>
                      <div className="results-row-meta">
                        <div className="result-name">
                          {nominee.imageUrl && (
                            <img src={nominee.imageUrl} alt={nominee.nomineeName} className="tiny-logo" />
                          )}
                          <strong>{nominee.nomineeName}</strong>
                        </div>
                        <span>{nominee.votes} voix</span>
                      </div>
                      <div className="progress-track">
                        <div className="progress-fill" style={{ width: `${percent}%` }} />
                      </div>
                    </div>
                  );
                })}
              </div>
            </section>
          ))}
        </div>
      )}
    </div>
  );
}
