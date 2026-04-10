import { useState } from "react";
import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { api } from "../api";
import { useAuth } from "../auth";
import { Panel } from "../components/Panel";
import type { Role } from "../types";

function roleLabel(role: Role) {
  switch (role) {
    case "super_admin":
      return "Super admin";
    case "vote_admin":
      return "Admin de vote";
    case "voter":
      return "Votant";
  }
}

export function UsersPage() {
  const { accessToken } = useAuth();
  const queryClient = useQueryClient();
  const [form, setForm] = useState({
    email: "",
    displayName: "",
    role: "voter" as Role,
    password: ""
  });
  const [csv, setCsv] = useState("");
  const [notice, setNotice] = useState<string | null>(null);
  const [query, setQuery] = useState("");
  const [editingUserId, setEditingUserId] = useState<string | null>(null);
  const [editForm, setEditForm] = useState({
    displayName: "",
    email: "",
    role: "voter" as Role,
    active: true
  });

  const usersQuery = useQuery({
    queryKey: ["users"],
    queryFn: () => api.listUsers(accessToken!)
  });

  const createMutation = useMutation({
    mutationFn: () => api.createUser(accessToken!, form),
    onSuccess: () => {
      setForm({ email: "", displayName: "", role: "voter", password: "" });
      setNotice("Utilisateur créé avec succès.");
      void queryClient.invalidateQueries({ queryKey: ["users"] });
    }
  });

  const importMutation = useMutation({
    mutationFn: () => api.importUsersCsv(accessToken!, csv),
    onSuccess: () => {
      setNotice("Import terminé.");
      void queryClient.invalidateQueries({ queryKey: ["users"] });
    }
  });

  const filteredUsers = (usersQuery.data?.users ?? []).filter((user) => {
    const haystack = `${user.displayName} ${user.email} ${roleLabel(user.role)}`.toLowerCase();
    return haystack.includes(query.toLowerCase());
  });

  const updateMutation = useMutation({
    mutationFn: (userId: string) => api.updateUser(accessToken!, userId, editForm),
    onSuccess: () => {
      setNotice("Utilisateur mis à jour.");
      setEditingUserId(null);
      void queryClient.invalidateQueries({ queryKey: ["users"] });
    }
  });

  return (
    <section className="page-grid two-columns">
      <Panel title="Créer un utilisateur">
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
            Nom affiché
            <input
              value={form.displayName}
              onChange={(event) => setForm((current) => ({ ...current, displayName: event.target.value }))}
            />
          </label>
          <label>
            Email
            <input
              type="email"
              value={form.email}
              onChange={(event) => setForm((current) => ({ ...current, email: event.target.value }))}
            />
          </label>
          <label>
            Rôle
            <select
              value={form.role}
              onChange={(event) => setForm((current) => ({ ...current, role: event.target.value as Role }))}
            >
              <option value="super_admin">Super admin</option>
              <option value="vote_admin">Admin de vote</option>
              <option value="voter">Votant</option>
            </select>
          </label>
          <label>
            Mot de passe initial
            <input
              type="password"
              value={form.password}
              onChange={(event) => setForm((current) => ({ ...current, password: event.target.value }))}
            />
          </label>
          <button className="primary-button" type="submit" disabled={createMutation.isPending}>
            {createMutation.isPending ? "Création..." : "Ajouter"}
          </button>
        </form>
      </Panel>

      <Panel title="Import CSV">
        {importMutation.isError && (
          <div className="form-error">
            {importMutation.error instanceof Error ? importMutation.error.message : "Import impossible."}
          </div>
        )}
        <form
          className="stack"
          onSubmit={(event) => {
            event.preventDefault();
            setNotice(null);
            void importMutation.mutateAsync();
          }}
        >
          <p className="helper-text">
            Format attendu: <code>email,displayName,role,password</code>
          </p>
          <textarea value={csv} onChange={(event) => setCsv(event.target.value)} rows={10} />
          <button className="secondary-button" type="submit" disabled={importMutation.isPending}>
            {importMutation.isPending ? "Import en cours..." : "Importer les utilisateurs"}
          </button>
        </form>
      </Panel>

      <Panel title="Utilisateurs existants" className="full-span">
        <label>
          Rechercher
          <input value={query} onChange={(event) => setQuery(event.target.value)} placeholder="Nom, email, rôle..." />
        </label>
        <div className="table-grid">
          {filteredUsers.length === 0 ? (
            <div className="empty-state">
              <strong>Aucun utilisateur supplémentaire</strong>
              <p>Commencez par créer des comptes administrateurs ou votants depuis le formulaire.</p>
            </div>
          ) : (
            filteredUsers.map((user) => (
              <article className="list-row" key={user.id}>
                {editingUserId === user.id ? (
                  <form
                    className="stack admin-inline-form"
                    onSubmit={(event) => {
                      event.preventDefault();
                      setNotice(null);
                      void updateMutation.mutateAsync(user.id);
                    }}
                  >
                    <label>
                      Nom affiché
                      <input
                        value={editForm.displayName}
                        onChange={(event) => setEditForm((current) => ({ ...current, displayName: event.target.value }))}
                      />
                    </label>
                    <label>
                      Email
                      <input
                        type="email"
                        value={editForm.email}
                        onChange={(event) => setEditForm((current) => ({ ...current, email: event.target.value }))}
                      />
                    </label>
                    <div className="grid-two compact-grid">
                      <label>
                        Rôle
                        <select
                          value={editForm.role}
                          onChange={(event) => setEditForm((current) => ({ ...current, role: event.target.value as Role }))}
                        >
                          <option value="super_admin">Super admin</option>
                          <option value="vote_admin">Admin de vote</option>
                          <option value="voter">Votant</option>
                        </select>
                      </label>
                      <label>
                        Statut
                        <select
                          value={editForm.active ? "active" : "inactive"}
                          onChange={(event) =>
                            setEditForm((current) => ({ ...current, active: event.target.value === "active" }))
                          }
                        >
                          <option value="active">Actif</option>
                          <option value="inactive">Inactif</option>
                        </select>
                      </label>
                    </div>
                    {updateMutation.isError && (
                      <div className="form-error">
                        {updateMutation.error instanceof Error ? updateMutation.error.message : "Mise à jour impossible."}
                      </div>
                    )}
                    <div className="row-actions">
                      <button className="primary-button" type="submit" disabled={updateMutation.isPending}>
                        {updateMutation.isPending ? "Enregistrement..." : "Enregistrer"}
                      </button>
                      <button className="ghost-button" type="button" onClick={() => setEditingUserId(null)}>
                        Annuler
                      </button>
                    </div>
                  </form>
                ) : (
                  <>
                    <div>
                      <strong>{user.displayName}</strong>
                      <p>{user.email}</p>
                    </div>
                    <div className="row-actions admin-row-actions">
                      <span className="role-chip">{roleLabel(user.role)}</span>
                      <span className={user.active ? "soft-tag" : "soft-tag soft-tag-muted"}>
                        {user.active ? "Actif" : "Inactif"}
                      </span>
                      <button
                        className="ghost-button"
                        type="button"
                        onClick={() => {
                          setEditingUserId(user.id);
                          setEditForm({
                            displayName: user.displayName,
                            email: user.email,
                            role: user.role,
                            active: user.active
                          });
                        }}
                      >
                        Modifier
                      </button>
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
