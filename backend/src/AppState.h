#pragma once

#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "Domain.h"

namespace endorium {

class AppState {
  public:
    AppState();

    static std::string nowIso();

    std::optional<User> authenticate(const std::string &email, const std::string &password) const;
    std::optional<User> userFromAccessToken(const std::string &token) const;
    std::optional<User> userFromRefreshToken(const std::string &token) const;

    Json::Value listUsersJson() const;
    Json::Value listGroupsJson() const;
    Json::Value listElectionsJson(const User &viewer) const;
    Json::Value listMyElectionsJson(const User &user) const;

    Json::Value createUser(const Json::Value &payload);
    Json::Value updateUser(const std::string &userId, const Json::Value &payload);
    Json::Value importUsersFromCsv(const std::string &csv);

    Json::Value createGroup(const Json::Value &payload);
    Json::Value updateGroup(const std::string &groupId, const Json::Value &payload);
    Json::Value addGroupMembers(const std::string &groupId, const std::vector<std::string> &userIds);
    Json::Value removeGroupMember(const std::string &groupId, const std::string &userId);

    Json::Value upsertElection(const Json::Value &payload);
    Json::Value updateElection(const std::string &electionId, const Json::Value &payload, const User &actor);
    Json::Value transitionElection(const std::string &electionId, ElectionStatus status, const User &actor);
    bool deleteElection(const std::string &electionId, const User &actor);
    Json::Value getElectionDetailJson(const std::string &electionId, const User &actor) const;

    Json::Value getVoteJson(const std::string &slug, const User &user) const;
    Json::Value submitVote(const std::string &slug, const User &user, const Json::Value &payload);
    Json::Value getResultsJson(const std::string &slug) const;

    Json::Value uploadAsset(const std::string &fileName, const std::string &base64Data);

    Json::Value issueTokens(const User &user);
    Json::Value refreshTokens(const std::string &refreshToken);
    void logoutTokens(const std::string &accessToken, const std::string &refreshToken);
    Json::Value changePassword(const User &user, const std::string &currentPassword, const std::string &newPassword);

  private:
    mutable std::mutex mutex_;
    std::unordered_map<std::string, User> users_;
    std::unordered_map<std::string, Group> groups_;
    std::unordered_map<std::string, Election> elections_;
    std::unordered_map<std::string, Ballot> ballots_;
    std::unordered_map<std::string, SessionToken> accessTokens_;
    std::unordered_map<std::string, SessionToken> refreshTokens_;

    static std::string hashPassword(const std::string &password);
    static std::string uuid();
    static std::string slug();
    static std::string sanitizeFileName(const std::string &fileName);
    static std::string decodeBase64Payload(const std::string &payload);
    static std::string dataFilePath();

    bool canManageElection(const User &actor, const Election &election) const;
    bool isUserEligibleForElection(const Election &election, const User &user) const;
    void validateElection(const Election &election) const;
    void loadState();
    void saveStateUnlocked() const;
    void seed();
    void ensureElectionLinks(Election &election);
    void hydrateElection(Election &target, const Json::Value &payload);
    void freezeEligibleVoters(Election &election);
};

}  // namespace endorium
