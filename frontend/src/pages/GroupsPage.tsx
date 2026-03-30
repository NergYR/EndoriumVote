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

  const createMutation = useMutation({
    mutationFn: () => api.createGroup(accessToken!, { name, description }),
    onSuccess: () => {
      setName("");
      setDescription("");
      void queryClient.invalidateQueries({ queryKey: ["groups"] });
    }
  });

  const addMembersMutation = useMutation({
    mutationFn: () => api.addGroupMembers(accessToken!, selectedGroupId, selectedUserIds),
    onSuccess: () => {
      setSelectedUserIds([]);
      void queryClient.invalidateQueries({ queryKey: ["groups"] });
    }
  });

  return (
    <section className="page-grid two-columns">
      <Panel title="Créer un groupe">
        <form
          className="stack"
          onSubmit={(event) => {
            event.preventDefault();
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
          <button className="primary-button" type="submit">
            Créer le groupe
          </button>
        </form>
      </Panel>

      <Panel title="Ajouter des membres">
        <form
          className="stack"
          onSubmit={(event) => {
            event.preventDefault();
            if (!selectedGroupId) {
              return;
            }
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
            <select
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
          <button className="secondary-button" type="submit">
            Ajouter au groupe
          </button>
        </form>
      </Panel>

      <Panel title="Groupes existants" className="full-span">
        <div className="stack">
          {(groupsQuery.data?.groups ?? []).map((group) => (
            <article className="card-grid" key={group.id}>
              <div>
                <strong>{group.name}</strong>
                <p>{group.description || "Aucune description"}</p>
              </div>
              <div className="tag-wrap">
                {group.members.map((member) => (
                  <span className="soft-tag" key={member.id}>
                    {member.displayName}
                  </span>
                ))}
              </div>
            </article>
          ))}
        </div>
      </Panel>
    </section>
  );
}
