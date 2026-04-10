export type Role = "super_admin" | "vote_admin" | "voter";
export type ElectionStatus = "draft" | "scheduled" | "open" | "closed" | "archived";

export interface User {
  id: string;
  email: string;
  displayName: string;
  role: Role;
  active: boolean;
  mustChangePassword: boolean;
}

export interface Group {
  id: string;
  name: string;
  description?: string;
  members: User[];
}

export interface Nominee {
  id: string;
  name: string;
  description?: string;
  imageUrl?: string;
}

export interface ElectionCategory {
  id: string;
  name: string;
  description?: string;
  imageUrl?: string;
  excludedVoterIds: string[];
  nominees: Nominee[];
}

export interface ElectionSummary {
  id: string;
  name: string;
  description?: string;
  status: ElectionStatus;
  opensAt?: string;
  closesAt?: string;
  assignedAdmins: User[];
  participantUsers: User[];
  participantGroups: Group[];
  categoriesCount: number;
  voteLinkSlug: string;
  resultsLinkSlug: string;
}

export interface ElectionDetail extends ElectionSummary {
  imageUrl?: string;
  resultsVisibleFrom?: string;
  resultsVisibleUntil?: string;
  categories: ElectionCategory[];
}

export interface BallotElection {
  election: ElectionDetail;
  alreadySubmitted: boolean;
}

export interface ResultsCategory {
  categoryId: string;
  categoryName: string;
  categoryImageUrl?: string;
  totalVotes: number;
  nominees: Array<{
    nomineeId: string;
    nomineeName: string;
    votes: number;
    imageUrl?: string;
  }>;
}

export interface PublicResults {
  electionId: string;
  electionName: string;
  visible: boolean;
  reason?: string;
  categories: ResultsCategory[];
}

export interface AuthTokens {
  accessToken: string;
  refreshToken: string;
}

export interface AuthResponse extends AuthTokens {
  user: User;
}
