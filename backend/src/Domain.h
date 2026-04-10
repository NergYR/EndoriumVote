#pragma once

#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <json/json.h>

namespace endorium {

enum class Role {
    SuperAdmin,
    VoteAdmin,
    Voter
};

enum class ElectionStatus {
    Draft,
    Scheduled,
    Open,
    Closed,
    Archived
};

struct User {
    std::string id;
    std::string email;
    std::string displayName;
    std::string passwordHash;
    Role role{Role::Voter};
    bool active{true};
    bool mustChangePassword{false};
};

struct Group {
    std::string id;
    std::string name;
    std::string description;
    std::vector<std::string> memberIds;
};

struct Nominee {
    std::string id;
    std::string name;
    std::string description;
    std::string imageUrl;
};

struct ElectionCategory {
    std::string id;
    std::string name;
    std::string description;
    std::string imageUrl;
    std::vector<std::string> excludedVoterIds;
    std::vector<Nominee> nominees;
};

struct Election {
    std::string id;
    std::string name;
    std::string description;
    ElectionStatus status{ElectionStatus::Draft};
    std::string imageUrl;
    std::optional<std::string> opensAt;
    std::optional<std::string> closesAt;
    std::optional<std::string> resultsVisibleFrom;
    std::optional<std::string> resultsVisibleUntil;
    std::string voteLinkSlug;
    std::string resultsLinkSlug;
    std::vector<std::string> assignedAdminIds;
    std::vector<std::string> participantUserIds;
    std::vector<std::string> participantGroupIds;
    std::set<std::string> eligibleVoterIds;
    std::vector<ElectionCategory> categories;
};

struct Ballot {
    std::string id;
    std::string electionId;
    std::string userId;
    std::unordered_map<std::string, std::string> selections;
    std::string submittedAt;
};

struct SessionToken {
    std::string token;
    std::string userId;
    bool refresh{false};
};

inline std::string roleToString(Role role) {
    switch (role) {
    case Role::SuperAdmin:
        return "super_admin";
    case Role::VoteAdmin:
        return "vote_admin";
    case Role::Voter:
        return "voter";
    }
    return "voter";
}

inline Role roleFromString(std::string_view raw) {
    if (raw == "super_admin") {
        return Role::SuperAdmin;
    }
    if (raw == "vote_admin") {
        return Role::VoteAdmin;
    }
    return Role::Voter;
}

inline std::string statusToString(ElectionStatus status) {
    switch (status) {
    case ElectionStatus::Draft:
        return "draft";
    case ElectionStatus::Scheduled:
        return "scheduled";
    case ElectionStatus::Open:
        return "open";
    case ElectionStatus::Closed:
        return "closed";
    case ElectionStatus::Archived:
        return "archived";
    }
    return "draft";
}

inline ElectionStatus statusFromString(std::string_view raw) {
    if (raw == "scheduled") {
        return ElectionStatus::Scheduled;
    }
    if (raw == "open") {
        return ElectionStatus::Open;
    }
    if (raw == "closed") {
        return ElectionStatus::Closed;
    }
    if (raw == "archived") {
        return ElectionStatus::Archived;
    }
    return ElectionStatus::Draft;
}

inline Json::Value toJson(const User &user) {
    Json::Value value(Json::objectValue);
    value["id"] = user.id;
    value["email"] = user.email;
    value["displayName"] = user.displayName;
    value["role"] = roleToString(user.role);
    value["active"] = user.active;
    value["mustChangePassword"] = user.mustChangePassword;
    return value;
}

inline Json::Value toJson(const Group &group, const std::unordered_map<std::string, User> &users) {
    Json::Value value(Json::objectValue);
    value["id"] = group.id;
    value["name"] = group.name;
    value["description"] = group.description;
    Json::Value members(Json::arrayValue);
    for (const auto &memberId : group.memberIds) {
        auto found = users.find(memberId);
        if (found != users.end()) {
            members.append(toJson(found->second));
        }
    }
    value["members"] = members;
    return value;
}

inline Json::Value toJson(const Nominee &nominee) {
    Json::Value value(Json::objectValue);
    value["id"] = nominee.id;
    value["name"] = nominee.name;
    value["description"] = nominee.description;
    value["imageUrl"] = nominee.imageUrl;
    return value;
}

inline Json::Value toJson(const ElectionCategory &category) {
    Json::Value value(Json::objectValue);
    value["id"] = category.id;
    value["name"] = category.name;
    value["description"] = category.description;
    value["imageUrl"] = category.imageUrl;
    Json::Value excludedVoterIds(Json::arrayValue);
    for (const auto &userId : category.excludedVoterIds) {
        excludedVoterIds.append(userId);
    }
    value["excludedVoterIds"] = excludedVoterIds;
    Json::Value nominees(Json::arrayValue);
    for (const auto &nominee : category.nominees) {
        nominees.append(toJson(nominee));
    }
    value["nominees"] = nominees;
    return value;
}

inline Json::Value toElectionJson(const Election &election,
                                  const std::unordered_map<std::string, User> &users,
                                  const std::unordered_map<std::string, Group> &groups,
                                  bool includeCategories) {
    Json::Value value(Json::objectValue);
    value["id"] = election.id;
    value["name"] = election.name;
    value["description"] = election.description;
    value["status"] = statusToString(election.status);
    value["imageUrl"] = election.imageUrl;
    if (election.opensAt.has_value()) {
        value["opensAt"] = election.opensAt.value();
    }
    if (election.closesAt.has_value()) {
        value["closesAt"] = election.closesAt.value();
    }
    if (election.resultsVisibleFrom.has_value()) {
        value["resultsVisibleFrom"] = election.resultsVisibleFrom.value();
    }
    if (election.resultsVisibleUntil.has_value()) {
        value["resultsVisibleUntil"] = election.resultsVisibleUntil.value();
    }
    value["voteLinkSlug"] = election.voteLinkSlug;
    value["resultsLinkSlug"] = election.resultsLinkSlug;
    value["categoriesCount"] = static_cast<Json::UInt64>(election.categories.size());

    Json::Value assignedAdmins(Json::arrayValue);
    for (const auto &userId : election.assignedAdminIds) {
        auto found = users.find(userId);
        if (found != users.end()) {
            assignedAdmins.append(toJson(found->second));
        }
    }
    value["assignedAdmins"] = assignedAdmins;

    Json::Value participantUsers(Json::arrayValue);
    for (const auto &userId : election.participantUserIds) {
        auto found = users.find(userId);
        if (found != users.end()) {
            participantUsers.append(toJson(found->second));
        }
    }
    value["participantUsers"] = participantUsers;

    Json::Value participantGroups(Json::arrayValue);
    for (const auto &groupId : election.participantGroupIds) {
        auto found = groups.find(groupId);
        if (found != groups.end()) {
            participantGroups.append(toJson(found->second, users));
        }
    }
    value["participantGroups"] = participantGroups;

    if (includeCategories) {
        Json::Value categories(Json::arrayValue);
        for (const auto &category : election.categories) {
            categories.append(toJson(category));
        }
        value["categories"] = categories;
    }

    return value;
}

}  // namespace endorium
