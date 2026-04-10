import {
  createContext,
  useContext,
  useEffect,
  useMemo,
  useState,
  type ReactNode
} from "react";
import { api } from "./api";
import type { AuthResponse, User } from "./types";

interface AuthState {
  user: User | null;
  accessToken: string | null;
  refreshToken: string | null;
  loading: boolean;
  login: (email: string, password: string) => Promise<void>;
  logout: () => Promise<void>;
  changePassword: (currentPassword: string, newPassword: string) => Promise<void>;
}

const AuthContext = createContext<AuthState | null>(null);

const ACCESS_KEY = "endorium-access-token";
const REFRESH_KEY = "endorium-refresh-token";

function persistSession(payload: AuthResponse | null) {
  if (!payload) {
    window.localStorage.removeItem(ACCESS_KEY);
    window.localStorage.removeItem(REFRESH_KEY);
    return;
  }

  window.localStorage.setItem(ACCESS_KEY, payload.accessToken);
  window.localStorage.setItem(REFRESH_KEY, payload.refreshToken);
}

export function AuthProvider({ children }: { children: ReactNode }) {
  const [user, setUser] = useState<User | null>(null);
  const [accessToken, setAccessToken] = useState<string | null>(null);
  const [refreshToken, setRefreshToken] = useState<string | null>(null);
  const [loading, setLoading] = useState(true);

  useEffect(() => {
    const savedAccess = window.localStorage.getItem(ACCESS_KEY);
    const savedRefresh = window.localStorage.getItem(REFRESH_KEY);

    if (!savedAccess || !savedRefresh) {
      setLoading(false);
      return;
    }

    api
      .me(savedAccess)
      .then((response) => {
        setUser(response.user);
        setAccessToken(savedAccess);
        setRefreshToken(savedRefresh);
      })
      .catch(async () => {
        try {
          const refreshed = await api.refresh(savedRefresh);
          persistSession(refreshed);
          setUser(refreshed.user);
          setAccessToken(refreshed.accessToken);
          setRefreshToken(refreshed.refreshToken);
        } catch {
          persistSession(null);
        }
      })
      .finally(() => setLoading(false));
  }, []);

  const value = useMemo<AuthState>(
    () => ({
      user,
      accessToken,
      refreshToken,
      loading,
      login: async (email: string, password: string) => {
        const response = await api.login(email, password);
        persistSession(response);
        setUser(response.user);
        setAccessToken(response.accessToken);
        setRefreshToken(response.refreshToken);
      },
      logout: async () => {
        if (accessToken && refreshToken) {
          await api.logout(accessToken, refreshToken).catch(() => undefined);
        }
        persistSession(null);
        setUser(null);
        setAccessToken(null);
        setRefreshToken(null);
      },
      changePassword: async (currentPassword: string, newPassword: string) => {
        if (!accessToken) {
          throw new Error("Session introuvable");
        }
        const response = await api.changePassword(accessToken, currentPassword, newPassword);
        setUser(response.user);
      }
    }),
    [accessToken, loading, refreshToken, user]
  );

  return <AuthContext.Provider value={value}>{children}</AuthContext.Provider>;
}

export function useAuth() {
  const context = useContext(AuthContext);
  if (!context) {
    throw new Error("useAuth must be used within AuthProvider");
  }

  return context;
}
