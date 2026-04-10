import { useState } from "react";
import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { api } from "../api";
import { useAuth } from "../auth";
import { Panel } from "../components/Panel";

export function GroupsPage() {
  const { accessToken } = useAuth();
  const queryClient = useQueryClient();
  const groupsQuery = useQuery({
    queryKey: ["groups"],
    queryFn: () => api.listGroups(accessToken!)
  });
  const usersQuery = useQuery({
    queryKey: ["users"],
    queryFn: () => api.listUsers(accessToken!)
  });
  const [name, setName] = useState("");
  const [description, setDescription] = useState("");
  const [selectedGroupId, setSelectedGroupId] = useState<string>("");
  const [selectedUserIds, setSelectedUserIds] = useState<string[]>([]);
  const [notice, setNotice] = useState<string | null>(null);
  const [query, setQuery] = useState("");
  const [editingGroupId, setEditingGroupId] = useState<string | null>(null);
  const [groupForm, setGroupForm] = useState({ name: "", description: "" });

  const createMutation = useMutation({
    mutationFn: () => api.createGroup(accessToken!, { name, description }),
    onSuccess: () => {
      setName("");
      setDescription("");
      setNotice("Groupe créé.");
      void queryClient.invalidateQueries({ queryKey: ["groups"] });
    }
  });

  const addMembersMutation = useMutation({
    mutationFn: () => api.addGroupMembers(accessToken!, selectedGroupId, selectedUserIds),
    onSuccess: () => {
      setSelectedUserIds([]);
      setNotice("Membres ajoutés au groupe.");
      void queryClient.invalidateQueries({ queryKey: ["groups"] });
    }
  });

  const updateGroupMutation = useMutation({
    mutationFn: (groupId: string) => api.updateGroup(accessToken!, groupId, groupForm),
    onSuccess: () => {
      setNotice("Groupe mis à jour.");
      setEditingGroupId(null);
      void queryClient.invalidateQueries({ queryKey: ["groups"] });
    }
  });

  const removeMemberMutation = useMutation({
    mutationFn: ({ groupId, userId }: { groupId: string; userId: string }) =>
      api.removeGroupMember(accessToken!, groupId, userId),
    onSuccess: () => {
      setNotice("Membre retiré du groupe.");
      void queryClient.invalidateQueries({ queryKey: ["groups"] });
    }
  });

  const filteredGroups = (groupsQuery.data?.groups ?? []).filter((group) => {
    const haystack = `${group.name} ${group.description ?? ""} ${group.members.map((member) => member.displayName).join(" ")}`.toLowerCase();
    return haystack.includes(query.toLowerCase());
  });

  return (
    <section className="page-grid two-columns">
      <Panel title="Créer un groupe">
        {notice && <div className="success-banner">{notice}</div>}
        {createMutation.isError && (
          <div className="form-error">
            {createMutation.error instanceof Error ? createMutation.error.message : "Création impossible."}
          </div>
        )}
        <form
          className="stack"
          onSubmit={(event) => {
            event.preventDefault();
            setNotice(null);
            void createMutation.mutateAsync();
          }}
        >
          <label>
            Nom
            <input value={name} onChange={(event) => setName(event.target.value)} />
          </label>
          <label>
            Description
            <textarea value={description} onChange={(event) => setDescription(event.target.value)} rows={5} />
          </label>
          <button className="primary-button" type="submit" disabled={createMutation.isPending}>
            {createMutation.isPending ? "Création..." : "Créer le groupe"}
          </button>
        </form>
      </Panel>

      <Panel title="Ajouter des membres">
        {addMembersMutation.isError && (
          <div className="form-error">
            {addMembersMutation.error instanceof Error ? addMembersMutation.error.message : "Mise à jour impossible."}
          </div>
        )}
        <form
          className="stack"
          onSubmit={(event) => {
            event.preventDefault();
            if (!selectedGroupId) {
              return;
            }
            setNotice(null);
            void addMembersMutation.mutateAsync();
          }}
        >
          <label>
            Groupe
            <select value={selectedGroupId} onChange={(event) => setSelectedGroupId(event.target.value)}>
              <option value="">Choisir un groupe</option>
              {(groupsQuery.data?.groups ?? []).map((group) => (
                <option key={group.id} value={group.id}>
                  {group.name}
                </option>
              ))}
            </select>
          </label>
          <label>
            Membres
            <span className="helper-text">Maintenez Ctrl ou Cmd pour sélectionner plusieurs comptes.</span>
            <select
              className="multi-select"
              multiple
              value={selectedUserIds}
              onChange={(event) =>
                setSelectedUserIds(Array.from(event.target.selectedOptions).map((option) => option.value))
              }
            >
              {(usersQuery.data?.users ?? []).map((user) => (
                <option key={user.id} value={user.id}>
                  {user.displayName} ({user.role})
                </option>
              ))}
            </select>
          </label>
          <button className="secondary-button" type="submit" disabled={!selectedGroupId || selectedUserIds.length === 0 || addMembersMutation.isPending}>
            {addMembersMutation.isPending ? "Ajout..." : "Ajouter au groupe"}
          </button>
        </form>
      </Panel>

      <Panel title="Groupes existants" className="full-span">
        <label>
          Rechercher
          <input value={query} onChange={(event) => setQuery(event.target.value)} placeholder="Nom du groupe ou membre..." />
        </label>
        <div className="stack">
          {filteredGroups.length === 0 ? (
            <div className="empty-state">
              <strong>Aucun groupe configuré</strong>
              <p>Créez un premier groupe pour affecter rapidement des participants à un scrutin.</p>
            </div>
          ) : (
            filteredGroups.map((group) => (
              <article className="card-grid" key={group.id}>
                {editingGroupId === group.id ? (
                  <form
                    className="stack admin-inline-form"
                    onSubmit={(event) => {
                      event.preventDefault();
                      setNotice(null);
                      void updateGroupMutation.mutateAsync(group.id);
                    }}
                  >
                    <label>
                      Nom
                      <input
                        value={groupForm.name}
                        onChange={(event) => setGroupForm((current) => ({ ...current, name: event.target.value }))}
                      />
                    </label>
                    <label>
                      Description
                      <textarea
                        rows={4}
                        value={groupForm.description}
                        onChange={(event) => setGroupForm((current) => ({ ...current, description: event.target.value }))}
                      />
                    </label>
                    {updateGroupMutation.isError && (
                      <div className="form-error">
                        {updateGroupMutation.error instanceof Error ? updateGroupMutation.error.message : "Mise à jour impossible."}
                      </div>
                    )}
                    <div className="row-actions">
                      <button className="primary-button" type="submit" disabled={updateGroupMutation.isPending}>
                        {updateGroupMutation.isPending ? "Enregistrement..." : "Enregistrer"}
                      </button>
                      <button className="ghost-button" type="button" onClick={() => setEditingGroupId(null)}>
                        Annuler
                      </button>
                    </div>
                  </form>
                ) : (
                  <>
                    <div className="group-card-header">
                      <div>
                        <strong>{group.name}</strong>
                        <p>{group.description || "Aucune description"}</p>
                      </div>
                      <button
                        className="ghost-button"
                        type="button"
                        onClick={() => {
                          setEditingGroupId(group.id);
                          setGroupForm({ name: group.name, description: group.description ?? "" });
                        }}
                      >
                        Modifier
                      </button>
                    </div>
                    <div className="tag-wrap">
                      {group.members.length === 0 ? (
                        <span className="soft-tag">Aucun membre</span>
                      ) : (
                        group.members.map((member) => (
                          <span className="member-chip" key={member.id}>
                            <span>{member.displayName}</span>
                            <button
                              className="chip-action"
                              type="button"
                              onClick={() => {
                                setNotice(null);
                                void removeMemberMutation.mutateAsync({ groupId: group.id, userId: member.id });
                              }}
                              aria-label={`Retirer ${member.displayName}`}
                            >
                              ×
                            </button>
                          </span>
                        ))
                      )}
                    </div>
                  </>
                )}
              </article>
            ))
          )}
        </div>
      </Panel>
    </section>
  );
}
