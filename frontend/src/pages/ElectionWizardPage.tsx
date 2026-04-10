import { useEffect, useState, type Dispatch, type SetStateAction } from "react";
import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { useNavigate, useParams } from "react-router-dom";
import { api } from "../api";
import { useAuth } from "../auth";
import { Panel } from "../components/Panel";
import type { ElectionCategory, ElectionDetail, Group, Nominee, User } from "../types";

interface ValidationIssue {
  step: number;
  message: string;
}

function toggleUser(selected: User[], allUsers: User[], userId: string) {
  if (selected.some((user) => user.id === userId)) {
    return selected.filter((user) => user.id !== userId);
  }
  const match = allUsers.find((user) => user.id === userId);
  return match ? [...selected, match] : selected;
}

function toggleGroup(selected: Group[], allGroups: Group[], groupId: string) {
  if (selected.some((group) => group.id === groupId)) {
    return selected.filter((group) => group.id !== groupId);
  }
  const match = allGroups.find((group) => group.id === groupId);
  return match ? [...selected, match] : selected;
}

function toggleId(selected: string[], id: string) {
  if (selected.includes(id)) {
    return selected.filter((entry) => entry !== id);
  }
  return [...selected, id];
}

function toDateTimeLocal(value?: string) {
  if (!value) {
    return "";
  }
  return value.slice(0, 16);
}

async function fileToDataUrl(file: File): Promise<string> {
  return new Promise((resolve, reject) => {
    const reader = new FileReader();
    reader.onload = () => {
      if (typeof reader.result !== "string") {
        reject(new Error("Impossible de lire le fichier"));
        return;
      }
      resolve(reader.result);
    };
    reader.onerror = () => reject(new Error("Impossible de lire le fichier"));
    reader.readAsDataURL(file);
  });
}

function makePublicPath(slug: string | undefined, prefix: "/vote" | "/results") {
  if (!slug) {
    return "";
  }
  return `${window.location.origin}${prefix}/${slug}`;
}

function validateDraft(draft: ElectionDetail): ValidationIssue[] {
  const issues: ValidationIssue[] = [];

  if (!draft.name.trim()) {
    issues.push({ step: 0, message: "Ajoutez un nom pour le vote." });
  }

  if (draft.assignedAdmins.length === 0) {
    issues.push({ step: 1, message: "Sélectionnez au moins un administrateur responsable." });
  }

  if (draft.participantUsers.length === 0 && draft.participantGroups.length === 0) {
    issues.push({ step: 2, message: "Ajoutez au moins un participant ou un groupe éligible." });
  }

  if (draft.categories.length === 0) {
    issues.push({ step: 3, message: "Créez au moins une catégorie." });
  }

  draft.categories.forEach((category, categoryIndex) => {
    if (!category.name.trim()) {
      issues.push({ step: 3, message: `La catégorie ${categoryIndex + 1} doit avoir un nom.` });
    }

    if (category.nominees.length === 0) {
      issues.push({ step: 4, message: `La catégorie ${categoryIndex + 1} doit contenir au moins un nominé.` });
    }

    category.nominees.forEach((nominee, nomineeIndex) => {
      if (!nominee.name.trim()) {
        issues.push({
          step: 4,
          message: `Le nominé ${nomineeIndex + 1} de la catégorie ${categoryIndex + 1} doit avoir un nom.`
        });
      }
    });
  });

  if (draft.opensAt && draft.closesAt && draft.opensAt > draft.closesAt) {
    issues.push({ step: 5, message: "La date d'ouverture doit être antérieure a la date de clôture." });
  }

  if (
    draft.resultsVisibleFrom &&
    draft.resultsVisibleUntil &&
    draft.resultsVisibleFrom > draft.resultsVisibleUntil
  ) {
    issues.push({ step: 5, message: "La fenetre de visibilité des résultats est incohérente." });
  }

  return issues;
}

function SelectionGrid<T extends User | Group>({
  items,
  selectedIds,
  onToggle
}: {
  items: T[];
  selectedIds: string[];
  onToggle: (id: string) => void;
}) {
  return (
    <div className="selection-grid">
      {items.map((item) => (
        <button
          className={selectedIds.includes(item.id) ? "select-card active" : "select-card"}
          key={item.id}
          onClick={() => onToggle(item.id)}
          type="button"
        >
          <strong>{"displayName" in item ? item.displayName : item.name}</strong>
          <span>{"email" in item ? item.email : item.description || "Groupe"}</span>
        </button>
      ))}
    </div>
  );
}

function ImageField({
  label,
  value,
  onChange,
  onUpload,
  hint
}: {
  label: string;
  value?: string;
  onChange: (value: string) => void;
  onUpload: (file: File) => Promise<void>;
  hint?: string;
}) {
  const [uploading, setUploading] = useState(false);

  return (
    <div className="image-field">
      <label>
        {label}
        <input
          type="url"
          value={value ?? ""}
          onChange={(event) => onChange(event.target.value)}
          placeholder="/uploads/asset.png ou URL distante"
        />
      </label>
      <label className="file-upload">
        Importer une image
        <input
          type="file"
          accept="image/*"
          onChange={async (event) => {
            const file = event.target.files?.[0];
            if (!file) {
              return;
            }
            try {
              setUploading(true);
              await onUpload(file);
            } finally {
              setUploading(false);
              event.target.value = "";
            }
          }}
        />
      </label>
      {uploading && <span className="helper-text">Upload en cours…</span>}
      {hint && <span className="helper-text">{hint}</span>}
      {value && (
        <div className="image-preview-frame">
          <img src={value} alt={label} className="image-preview" />
        </div>
      )}
    </div>
  );
}

function QrCodeCard({ title, value }: { title: string; value: string }) {
  const qrUrl = `https://api.qrserver.com/v1/create-qr-code/?size=180x180&data=${encodeURIComponent(value)}`;

  return (
    <div className="qr-card">
      <div className="eyebrow">{title}</div>
      <div className="qr-frame">
        <img src={qrUrl} alt={`QR code ${title}`} className="qr-image" />
      </div>
    </div>
  );
}

function CategoryEditor({
  draft,
  onChange,
  uploadImage,
  voters
}: {
  draft: ElectionDetail;
  onChange: Dispatch<SetStateAction<ElectionDetail>>;
  uploadImage: (file: File) => Promise<string>;
  voters: User[];
}) {
  const updateCategory = (categoryIndex: number, updater: (category: ElectionCategory) => ElectionCategory) => {
    onChange((current) => {
      const categories = [...current.categories];
      categories[categoryIndex] = updater(categories[categoryIndex]);
      return { ...current, categories, categoriesCount: categories.length };
    });
  };

  return (
    <div className="stack">
      {draft.categories.map((category, categoryIndex) => {
        const excludedVoterIds = category.excludedVoterIds ?? [];

        return (
          <article className="card-grid" key={category.id}>
          <div className="panel-header">
            <h3>Catégorie {categoryIndex + 1}</h3>
            <button
              className="danger-button"
              type="button"
              onClick={() =>
                onChange((current) => {
                  const categories = current.categories.filter((entry) => entry.id !== category.id);
                  return { ...current, categories, categoriesCount: categories.length };
                })
              }
            >
              Supprimer
            </button>
          </div>
          <label>
            Nom
            <input
              value={category.name}
              onChange={(event) => updateCategory(categoryIndex, (current) => ({ ...current, name: event.target.value }))}
            />
          </label>
          <label>
            Description
            <input
              value={category.description ?? ""}
              onChange={(event) =>
                updateCategory(categoryIndex, (current) => ({ ...current, description: event.target.value }))
              }
            />
          </label>
          <ImageField
            label="Logo catégorie"
            value={category.imageUrl}
            onChange={(value) => updateCategory(categoryIndex, (current) => ({ ...current, imageUrl: value }))}
            onUpload={async (file) => {
              const url = await uploadImage(file);
              updateCategory(categoryIndex, (current) => ({ ...current, imageUrl: url }));
            }}
          />
          <div className="stack">
            <strong>Exclusions de vote pour cette catégorie</strong>
            <span className="helper-text">
              Optionnel. Les votants sélectionnés ne verront pas cette catégorie sur leur bulletin.
            </span>
            {excludedVoterIds.length > 0 && (
              <div className="tag-wrap">
                {excludedVoterIds.map((userId) => {
                  const user = voters.find((entry) => entry.id === userId);
                  return (
                    <span className="soft-tag" key={userId}>
                      {user?.displayName ?? user?.email ?? "Votant"}
                    </span>
                  );
                })}
              </div>
            )}
            <SelectionGrid
              items={voters}
              selectedIds={excludedVoterIds}
              onToggle={(userId) =>
                updateCategory(categoryIndex, (current) => ({
                  ...current,
                  excludedVoterIds: toggleId(current.excludedVoterIds ?? [], userId)
                }))
              }
            />
          </div>
          </article>
        );
      })}
      <button
        className="secondary-button"
        type="button"
        onClick={() =>
          onChange((current) => ({
            ...current,
            categories: [
              ...current.categories,
              {
                id: crypto.randomUUID(),
                name: `Catégorie ${current.categories.length + 1}`,
                description: "",
                imageUrl: "",
                excludedVoterIds: [],
                nominees: []
              }
            ],
            categoriesCount: current.categories.length + 1
          }))
        }
      >
        Ajouter une catégorie
      </button>
    </div>
  );
}

function NomineeEditor({
  draft,
  onChange,
  uploadImage
}: {
  draft: ElectionDetail;
  onChange: Dispatch<SetStateAction<ElectionDetail>>;
  uploadImage: (file: File) => Promise<string>;
}) {
  const updateNominee = (
    categoryIndex: number,
    nomineeIndex: number,
    updater: (nominee: Nominee) => Nominee
  ) => {
    onChange((current) => {
      const categories = [...current.categories];
      const nominees = [...categories[categoryIndex].nominees];
      nominees[nomineeIndex] = updater(nominees[nomineeIndex]);
      categories[categoryIndex] = { ...categories[categoryIndex], nominees };
      return { ...current, categories };
    });
  };

  return (
    <div className="stack">
      {draft.categories.map((category, categoryIndex) => (
        <article className="panel nested-panel" key={category.id}>
          <div className="panel-header">
            <h3>{category.name || `Catégorie ${categoryIndex + 1}`}</h3>
          </div>
          <div className="stack">
            {category.nominees.map((nominee, nomineeIndex) => (
              <div className="card-grid" key={nominee.id}>
                <div className="panel-header">
                  <strong>Nominé {nomineeIndex + 1}</strong>
                  <button
                    className="danger-button"
                    type="button"
                    onClick={() =>
                      onChange((current) => {
                        const categories = [...current.categories];
                        categories[categoryIndex] = {
                          ...categories[categoryIndex],
                          nominees: categories[categoryIndex].nominees.filter((entry) => entry.id !== nominee.id)
                        };
                        return { ...current, categories };
                      })
                    }
                  >
                    Supprimer
                  </button>
                </div>
                <label>
                  Nom du nominé
                  <input
                    value={nominee.name}
                    onChange={(event) =>
                      updateNominee(categoryIndex, nomineeIndex, (current) => ({ ...current, name: event.target.value }))
                    }
                  />
                </label>
                <label>
                  Description
                  <input
                    value={nominee.description ?? ""}
                    onChange={(event) =>
                      updateNominee(categoryIndex, nomineeIndex, (current) => ({
                        ...current,
                        description: event.target.value
                      }))
                    }
                  />
                </label>
                <ImageField
                  label="Logo nominé"
                  value={nominee.imageUrl}
                  onChange={(value) => updateNominee(categoryIndex, nomineeIndex, (current) => ({ ...current, imageUrl: value }))}
                  onUpload={async (file) => {
                    const url = await uploadImage(file);
                    updateNominee(categoryIndex, nomineeIndex, (current) => ({ ...current, imageUrl: url }));
                  }}
                />
              </div>
            ))}
            <button
              className="secondary-button"
              type="button"
              onClick={() =>
                onChange((current) => {
                  const categories = [...current.categories];
                  const nominees = [...categories[categoryIndex].nominees];
                  nominees.push({
                    id: crypto.randomUUID(),
                    name: `Nominé ${nominees.length + 1}`,
                    description: "",
                    imageUrl: ""
                  });
                  categories[categoryIndex] = { ...categories[categoryIndex], nominees };
                  return { ...current, categories };
                })
              }
            >
              Ajouter un nominé
            </button>
          </div>
        </article>
      ))}
    </div>
  );
}

const EMPTY_DRAFT: ElectionDetail = {
  id: "",
  name: "",
  description: "",
  status: "draft",
  assignedAdmins: [],
  participantUsers: [],
  participantGroups: [],
  categoriesCount: 0,
  voteLinkSlug: "",
  resultsLinkSlug: "",
  categories: []
};

export function ElectionWizardPage() {
  const { accessToken } = useAuth();
  const { electionId } = useParams();
  const navigate = useNavigate();
  const queryClient = useQueryClient();
  const isEdit = Boolean(electionId);
  const [step, setStep] = useState(0);
  const [draft, setDraft] = useState<ElectionDetail>(EMPTY_DRAFT);
  const [copyMessage, setCopyMessage] = useState("");
  const [validationIssues, setValidationIssues] = useState<ValidationIssue[]>([]);

  const usersQuery = useQuery({
    queryKey: ["users"],
    queryFn: () => api.listUsers(accessToken!)
  });
  const groupsQuery = useQuery({
    queryKey: ["groups"],
    queryFn: () => api.listGroups(accessToken!)
  });
  const electionQuery = useQuery({
    queryKey: ["election", electionId],
    queryFn: () => api.getElection(accessToken!, electionId!),
    enabled: isEdit
  });

  useEffect(() => {
    if (electionQuery.data?.election) {
      setDraft(electionQuery.data.election);
      setValidationIssues([]);
    }
  }, [electionQuery.data]);

  const saveMutation = useMutation({
    mutationFn: async () => {
      if (isEdit && draft.id) {
        return api.updateElection(accessToken!, draft.id, draft);
      }
      return api.upsertElection(accessToken!, draft);
    },
    onSuccess: ({ election }) => {
      void queryClient.invalidateQueries({ queryKey: ["elections"] });
      setDraft(election);
      navigate(`/admin/elections/${election.id}`, { replace: true });
    }
  });

  const users = usersQuery.data?.users ?? [];
  const groups = groupsQuery.data?.groups ?? [];
  const steps = ["Infos", "Admins", "Participants", "Catégories", "Nominés", "Dates", "Liens"];

  const uploadImage = async (file: File) => {
    const contentBase64 = await fileToDataUrl(file);
    const result = await api.uploadAsset(accessToken!, {
      fileName: file.name,
      contentBase64
    });
    return result.url;
  };

  const copyLink = async (value: string, label: string) => {
    if (!value) {
      return;
    }
    try {
      await navigator.clipboard.writeText(value);
      setCopyMessage(`${label} copie`);
    } catch {
      setCopyMessage(`Impossible de copier ${label.toLowerCase()}`);
    }
    window.setTimeout(() => setCopyMessage(""), 1800);
  };

  const saveDraft = async () => {
    const issues = validateDraft(draft);
    setValidationIssues(issues);
    if (issues.length > 0) {
      setStep(issues[0].step);
      return;
    }
    await saveMutation.mutateAsync();
  };

  const currentStepIssues = validationIssues.filter((issue) => issue.step === step);

  const voteLink = makePublicPath(draft.voteLinkSlug, "/vote");
  const resultsLink = makePublicPath(draft.resultsLinkSlug, "/results");

  return (
    <section className="page-grid">
      <Panel title="Assistant de création de vote">
        <div className="wizard-steps">
          {steps.map((label, index) => (
            <button
              className={index === step ? "wizard-step active" : "wizard-step"}
              key={label}
              onClick={() => setStep(index)}
              type="button"
            >
              {index + 1}. {label}
            </button>
          ))}
        </div>
        <div className="wizard-summary">
          <span className="soft-tag">{draft.assignedAdmins.length} admin(s)</span>
          <span className="soft-tag">
            {draft.participantUsers.length + draft.participantGroups.length} source(s) de participants
          </span>
          <span className="soft-tag">{draft.categories.length} catégorie(s)</span>
          <span className="soft-tag">
            {draft.categories.reduce((total, category) => total + category.nominees.length, 0)} nominé(s)
          </span>
        </div>
      </Panel>

      <Panel title={steps[step]}>
        {currentStepIssues.length > 0 && (
          <div className="form-error stack">
            {currentStepIssues.map((issue) => (
              <span key={issue.message}>{issue.message}</span>
            ))}
          </div>
        )}
        {saveMutation.isError && (
          <div className="form-error">
            {saveMutation.error instanceof Error ? saveMutation.error.message : "Impossible de sauvegarder ce vote."}
          </div>
        )}
        {step === 0 && (
          <div className="stack">
            <label>
              Nom du vote
              <input
                value={draft.name}
                onChange={(event) => setDraft((current) => ({ ...current, name: event.target.value }))}
              />
            </label>
            <label>
              Description
              <textarea
                rows={4}
                value={draft.description ?? ""}
                onChange={(event) => setDraft((current) => ({ ...current, description: event.target.value }))}
              />
            </label>
            <ImageField
              label="Image principale du vote"
              value={draft.imageUrl}
              onChange={(value) => setDraft((current) => ({ ...current, imageUrl: value }))}
              onUpload={async (file) => {
                const url = await uploadImage(file);
                setDraft((current) => ({ ...current, imageUrl: url }));
              }}
              hint="Formats recommandés: PNG ou JPG."
            />
          </div>
        )}

        {step === 1 && (
          <SelectionGrid
            items={users.filter((user) => user.role === "super_admin" || user.role === "vote_admin")}
            selectedIds={draft.assignedAdmins.map((user) => user.id)}
            onToggle={(userId) =>
              setDraft((current) => ({
                ...current,
                assignedAdmins: toggleUser(current.assignedAdmins, users, userId)
              }))
            }
          />
        )}

        {step === 2 && (
          <div className="selection-columns">
            <div>
              <h3>Utilisateurs participants</h3>
              <SelectionGrid
                items={users.filter((user) => user.role === "voter")}
                selectedIds={draft.participantUsers.map((user) => user.id)}
                onToggle={(userId) =>
                  setDraft((current) => ({
                    ...current,
                    participantUsers: toggleUser(current.participantUsers, users, userId)
                  }))
                }
              />
            </div>
            <div>
              <h3>Groupes participants</h3>
              <SelectionGrid
                items={groups}
                selectedIds={draft.participantGroups.map((group) => group.id)}
                onToggle={(groupId) =>
                  setDraft((current) => ({
                    ...current,
                    participantGroups: toggleGroup(current.participantGroups, groups, groupId)
                  }))
                }
              />
            </div>
          </div>
        )}

        {step === 3 && (
          <CategoryEditor
            draft={draft}
            onChange={setDraft}
            uploadImage={uploadImage}
            voters={users.filter((user) => user.role === "voter")}
          />
        )}
        {step === 4 && <NomineeEditor draft={draft} onChange={setDraft} uploadImage={uploadImage} />}

        {step === 5 && (
          <div className="grid-two">
            <label>
              Ouverture
              <input
                type="datetime-local"
                value={toDateTimeLocal(draft.opensAt)}
                onChange={(event) => setDraft((current) => ({ ...current, opensAt: event.target.value }))}
              />
            </label>
            <label>
              Clôture
              <input
                type="datetime-local"
                value={toDateTimeLocal(draft.closesAt)}
                onChange={(event) => setDraft((current) => ({ ...current, closesAt: event.target.value }))}
              />
            </label>
            <label>
              Résultats visibles à partir du
              <input
                type="datetime-local"
                value={toDateTimeLocal(draft.resultsVisibleFrom)}
                onChange={(event) =>
                  setDraft((current) => ({ ...current, resultsVisibleFrom: event.target.value }))
                }
              />
            </label>
            <label>
              Résultats visibles jusqu’au
              <input
                type="datetime-local"
                value={toDateTimeLocal(draft.resultsVisibleUntil)}
                onChange={(event) =>
                  setDraft((current) => ({ ...current, resultsVisibleUntil: event.target.value }))
                }
              />
            </label>
          </div>
        )}

        {step === 6 && (
          <div className="stack">
            <div className="helper-text">
              Le lien de vote fonctionne uniquement quand le scrutin est ouvert et pour un utilisateur éligible.
            </div>
            <div className="helper-text">
              Le lien de résultats publics fonctionne après fermeture ou archivage, selon la fenêtre de visibilité configurée.
            </div>
            <div className="card-grid link-box">
              <div>
                <div className="eyebrow">Lien de vote</div>
                <strong>{voteLink || "Généré à la sauvegarde"}</strong>
              </div>
              <button
                className="secondary-button"
                type="button"
                onClick={() => void copyLink(voteLink, "Lien de vote")}
                disabled={!voteLink}
              >
                Copier
              </button>
            </div>
            {voteLink && <QrCodeCard title="QR code du lien de vote" value={voteLink} />}
            <div className="card-grid link-box">
              <div>
                <div className="eyebrow">Lien résultats publics</div>
                <strong>{resultsLink || "Généré à la sauvegarde"}</strong>
              </div>
              <button
                className="secondary-button"
                type="button"
                onClick={() => void copyLink(resultsLink, "Lien de résultats")}
                disabled={!resultsLink}
              >
                Copier
              </button>
            </div>
            {resultsLink && <QrCodeCard title="QR code des résultats publics" value={resultsLink} />}
            {copyMessage && <div className="success-banner">{copyMessage}</div>}
          </div>
        )}

        <div className="row-actions">
          <button className="ghost-button" type="button" onClick={() => setStep((current) => Math.max(0, current - 1))}>
            Précédent
          </button>
          <button
            className="secondary-button"
            type="button"
            onClick={() => setStep((current) => Math.min(steps.length - 1, current + 1))}
          >
            Suivant
          </button>
          <button
            className="primary-button"
            type="button"
            onClick={() => void saveDraft()}
            disabled={saveMutation.isPending}
          >
            {saveMutation.isPending ? "Sauvegarde..." : "Sauvegarder le vote"}
          </button>
        </div>
      </Panel>
    </section>
  );
}
