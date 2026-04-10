import type {
  AuthResponse,
  BallotElection,
  ElectionDetail,
  ElectionSummary,
  Group,
  PublicResults,
  User
} from "./types";

const API_BASE = import.meta.env.VITE_API_BASE ?? "";

type RequestOptions = RequestInit & {
  token?: string | null;
};

async function request<T>(path: string, options: RequestOptions = {}): Promise<T> {
  const headers = new Headers(options.headers);
  headers.set("Content-Type", "application/json");

  if (options.token) {
    headers.set("Authorization", `Bearer ${options.token}`);
  }

  const response = await fetch(`${API_BASE}${path}`, {
    ...options,
    headers
  });

  if (!response.ok) {
    const body = await response.json().catch(() => ({}));
    throw new Error(body.message ?? "Unexpected API error");
  }

  if (response.status === 204) {
    return undefined as T;
  }

  return (await response.json()) as T;
}

export const api = {
  login: (email: string, password: string) =>
    request<AuthResponse>("/api/auth/login", {
      method: "POST",
      body: JSON.stringify({ email, password })
    }),
  refresh: (refreshToken: string) =>
    request<AuthResponse>("/api/auth/refresh", {
      method: "POST",
      body: JSON.stringify({ refreshToken })
    }),
  me: (token: string) =>
    request<{ user: User }>("/api/auth/me", {
      token
    }),
  logout: (token: string, refreshToken: string) =>
    request<void>("/api/auth/logout", {
      method: "POST",
      token,
      body: JSON.stringify({ refreshToken })
    }),
  changePassword: (token: string, currentPassword: string, newPassword: string) =>
    request<{ user: User }>("/api/auth/change-password", {
      method: "POST",
      token,
      body: JSON.stringify({ currentPassword, newPassword })
    }),
  listUsers: (token: string) =>
    request<{ users: User[] }>("/api/admin/users", { token }),
  createUser: (token: string, payload: Partial<User> & { password: string }) =>
    request<{ user: User }>("/api/admin/users", {
      method: "POST",
      token,
      body: JSON.stringify(payload)
    }),
  updateUser: (token: string, id: string, payload: Partial<User>) =>
    request<{ user: User }>(`/api/admin/users/${id}`, {
      method: "PATCH",
      token,
      body: JSON.stringify(payload)
    }),
  importUsersCsv: (token: string, csv: string) =>
    request<{ imported: User[] }>("/api/admin/users/import", {
      method: "POST",
      token,
      body: JSON.stringify({ csv })
    }),
  listGroups: (token: string) =>
    request<{ groups: Group[] }>("/api/admin/groups", { token }),
  createGroup: (token: string, payload: { name: string; description?: string }) =>
    request<{ group: Group }>("/api/admin/groups", {
      method: "POST",
      token,
      body: JSON.stringify(payload)
    }),
  updateGroup: (token: string, id: string, payload: { name?: string; description?: string }) =>
    request<{ group: Group }>(`/api/admin/groups/${id}`, {
      method: "PATCH",
      token,
      body: JSON.stringify(payload)
    }),
  addGroupMembers: (token: string, groupId: string, userIds: string[]) =>
    request<{ group: Group }>(`/api/admin/groups/${groupId}/members`, {
      method: "POST",
      token,
      body: JSON.stringify({ userIds })
    }),
  removeGroupMember: (token: string, groupId: string, userId: string) =>
    request<{ group: Group }>(`/api/admin/groups/${groupId}/members/${userId}`, {
      method: "DELETE",
      token
    }),
  listElections: (token: string) =>
    request<{ elections: ElectionSummary[] }>("/api/admin/elections", { token }),
  getElection: (token: string, electionId: string) =>
    request<{ election: ElectionDetail }>(`/api/admin/elections/${electionId}`, { token }),
  upsertElection: (token: string, payload: Partial<ElectionDetail>) =>
    request<{ election: ElectionDetail }>("/api/admin/elections", {
      method: "POST",
      token,
      body: JSON.stringify(payload)
    }),
  updateElection: (token: string, electionId: string, payload: Partial<ElectionDetail>) =>
    request<{ election: ElectionDetail }>(`/api/admin/elections/${electionId}`, {
      method: "PATCH",
      token,
      body: JSON.stringify(payload)
    }),
  transitionElection: (token: string, electionId: string, action: "open" | "close" | "archive") =>
    request<{ election: ElectionDetail }>(`/api/admin/elections/${electionId}/${action}`, {
      method: "POST",
      token
    }),
  deleteElection: (token: string, electionId: string) =>
    request<void>(`/api/admin/elections/${electionId}`, {
      method: "DELETE",
      token
    }),
  uploadAsset: (token: string, payload: { fileName: string; contentBase64: string }) =>
    request<{ url: string }>("/api/admin/uploads", {
      method: "POST",
      token,
      body: JSON.stringify(payload)
    }),
  listMyElections: (token: string) =>
    request<{ elections: ElectionSummary[] }>("/api/my/elections", { token }),
  getVote: (token: string, slug: string) =>
    request<BallotElection>(`/api/vote/${slug}`, { token }),
  submitVote: (token: string, slug: string, selections: Record<string, string>) =>
    request<{ success: boolean }>(`/api/vote/${slug}/submit`, {
      method: "POST",
      token,
      body: JSON.stringify({ selections })
    }),
  getResults: (slug: string) =>
    request<PublicResults>(`/api/results/${slug}`)
};
