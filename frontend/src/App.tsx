import { Navigate, Route, Routes } from "react-router-dom";
import { ProtectedRoute } from "./components/Shell";
import { AdminDashboard } from "./pages/AdminDashboard";
import { ChangePasswordPage } from "./pages/ChangePasswordPage";
import { ElectionWizardPage } from "./pages/ElectionWizardPage";
import { ElectionsPage } from "./pages/ElectionsPage";
import { GroupsPage } from "./pages/GroupsPage";
import { LoginPage } from "./pages/LoginPage";
import { MyElectionsPage } from "./pages/MyElectionsPage";
import { PublicResultsPage } from "./pages/PublicResultsPage";
import { UsersPage } from "./pages/UsersPage";
import { VotePage } from "./pages/VotePage";

export default function App() {
  return (
    <Routes>
      <Route path="/login" element={<LoginPage />} />
      <Route path="/change-password" element={<ProtectedRoute />}>
        <Route index element={<ChangePasswordPage />} />
      </Route>
      <Route path="/results/:slug" element={<PublicResultsPage />} />
      <Route element={<ProtectedRoute />}>
        <Route path="/my" element={<MyElectionsPage />} />
        <Route path="/vote/:slug" element={<VotePage />} />
      </Route>
      <Route element={<ProtectedRoute roles={["super_admin", "vote_admin"]} />}>
        <Route path="/admin" element={<AdminDashboard />} />
        <Route path="/admin/users" element={<UsersPage />} />
        <Route path="/admin/groups" element={<GroupsPage />} />
        <Route path="/admin/elections" element={<ElectionsPage />} />
        <Route path="/admin/elections/new" element={<ElectionWizardPage />} />
        <Route path="/admin/elections/:electionId" element={<ElectionWizardPage />} />
      </Route>
      <Route path="*" element={<Navigate to="/login" replace />} />
    </Routes>
  );
}
