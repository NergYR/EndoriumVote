import { useState } from "react";
import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { api } from "../api";
import { useAuth } from "../auth";
import { Panel } from "../components/Panel";
import type { Role } from "../types";

export function UsersPage() {
  const { accessToken } = useAuth();
  const queryClient = useQueryClient();
  const [form, setForm] = useState({
    email: "",
    displayName: "",
    role: "voter" as Role,
    password: "password123"
  });
  const [csv, setCsv] = useState("email,displayName,role,password\nnew.user@endorium.dev,New User,voter,password123");

  const usersQuery = useQuery({
    queryKey: ["users"],
    queryFn: () => api.listUsers(accessToken!)
  });

  const createMutation = useMutation({
    mutationFn: () => api.createUser(accessToken!, form),
    onSuccess: () => {
      setForm({ email: "", displayName: "", role: "voter", password: "password123" });
      void queryClient.invalidateQueries({ queryKey: ["users"] });
    }
  });

  const importMutation = useMutation({
    mutationFn: () => api.importUsersCsv(accessToken!, csv),
    onSuccess: () => void queryClient.invalidateQueries({ queryKey: ["users"] })
  });

  return (
    <section className="page-grid two-columns">
      <Panel title="Créer un utilisateur">
        <form
          className="stack"
          onSubmit={(event) => {
            event.preventDefault();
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
              <option value="super_admin">super_admin</option>
              <option value="vote_admin">vote_admin</option>
              <option value="voter">voter</option>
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
            Ajouter
          </button>
        </form>
      </Panel>

      <Panel title="Import CSV">
        <form
          className="stack"
          onSubmit={(event) => {
            event.preventDefault();
            void importMutation.mutateAsync();
          }}
        >
          <textarea value={csv} onChange={(event) => setCsv(event.target.value)} rows={10} />
          <button className="secondary-button" type="submit" disabled={importMutation.isPending}>
            Importer les utilisateurs
          </button>
        </form>
      </Panel>

      <Panel title="Utilisateurs existants" className="full-span">
        <div className="table-grid">
          {(usersQuery.data?.users ?? []).map((user) => (
            <article className="list-row" key={user.id}>
              <div>
                <strong>{user.displayName}</strong>
                <p>{user.email}</p>
              </div>
              <span className="role-chip">{user.role}</span>
            </article>
          ))}
        </div>
      </Panel>
    </section>
  );
}
