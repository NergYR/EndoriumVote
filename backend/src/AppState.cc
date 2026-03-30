#include "AppState.h"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <regex>
#include <sstream>
#include <stdexcept>

#include <drogon/drogon.h>
#include <openssl/sha.h>

namespace fs = std::filesystem;

namespace endorium {

namespace {

Json::Value parseIds(const Json::Value &value) {
    Json::Value result(Json::arrayValue);
    if (!value.isArray()) {
        return result;
    }
    for (const auto &entry : value) {
        if (entry.isObject() && entry.isMember("id")) {
            result.append(entry["id"].asString());
        } else if (entry.isString()) {
            result.append(entry.asString());
        }
    }
    return result;
}

std::vector<std::string> toVector(const Json::Value &value) {
    std::vector<std::string> output;
    for (const auto &entry : value) {
        output.push_back(entry.asString());
    }
    return output;
}

bool resultsVisible(const Election &election) {
    const auto now = AppState::nowIso();
    if (election.status != ElectionStatus::Closed && election.status != ElectionStatus::Archived) {
        return false;
    }
    if (election.resultsVisibleFrom.has_value() && now < election.resultsVisibleFrom.value()) {
        return false;
    }
    if (election.resultsVisibleUntil.has_value() && now > election.resultsVisibleUntil.value()) {
        return false;
    }
    return true;
}

}  // namespace

AppState::AppState() {
    seed();
}

std::string AppState::hashPassword(const std::string &password) {
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256(reinterpret_cast<const unsigned char *>(password.c_str()), password.size(), hash);
    std::ostringstream output;
    output << std::hex;
    for (unsigned char part : hash) {
        output << std::setw(2) << std::setfill('0') << static_cast<int>(part);
    }
    return output.str();
}

std::string AppState::uuid() {
    return drogon::utils::getUuid();
}

std::string AppState::slug() {
    auto raw = drogon::utils::getUuid();
    raw.erase(std::remove(raw.begin(), raw.end(), '-'), raw.end());
    return raw.substr(0, 16);
}

std::string AppState::nowIso() {
    const auto now = std::chrono::system_clock::now();
    const auto asTimeT = std::chrono::system_clock::to_time_t(now);
    std::tm localTime{};
#ifdef _WIN32
    localtime_s(&localTime, &asTimeT);
#else
    localtime_r(&asTimeT, &localTime);
#endif
    std::ostringstream output;
    output << std::put_time(&localTime, "%Y-%m-%dT%H:%M");
    return output.str();
}

std::string AppState::sanitizeFileName(const std::string &fileName) {
    static const std::regex invalid("[^A-Za-z0-9._-]");
    return std::regex_replace(fileName, invalid, "_");
}

std::string AppState::decodeBase64Payload(const std::string &payload) {
    const auto separator = payload.find(',');
    const auto base = separator == std::string::npos ? payload : payload.substr(separator + 1);
    return drogon::utils::base64Decode(base);
}

std::optional<User> AppState::authenticate(const std::string &email, const std::string &password) const {
    std::scoped_lock lock(mutex_);
    const auto wantedHash = hashPassword(password);
    for (const auto &[_, user] : users_) {
        if (user.email == email && user.passwordHash == wantedHash && user.active) {
            return user;
        }
    }
    return std::nullopt;
}

std::optional<User> AppState::userFromAccessToken(const std::string &token) const {
    std::scoped_lock lock(mutex_);
    const auto found = accessTokens_.find(token);
    if (found == accessTokens_.end()) {
        return std::nullopt;
    }
    const auto userFound = users_.find(found->second.userId);
    if (userFound == users_.end()) {
        return std::nullopt;
    }
    return userFound->second;
}

std::optional<User> AppState::userFromRefreshToken(const std::string &token) const {
    std::scoped_lock lock(mutex_);
    const auto found = refreshTokens_.find(token);
    if (found == refreshTokens_.end()) {
        return std::nullopt;
    }
    const auto userFound = users_.find(found->second.userId);
    if (userFound == users_.end()) {
        return std::nullopt;
    }
    return userFound->second;
}

Json::Value AppState::issueTokens(const User &user) {
    std::scoped_lock lock(mutex_);
    const auto accessToken = slug() + slug();
    const auto refreshToken = slug() + slug();
    accessTokens_[accessToken] = SessionToken{accessToken, user.id, false};
    refreshTokens_[refreshToken] = SessionToken{refreshToken, user.id, true};

    Json::Value value(Json::objectValue);
    value["user"] = toJson(user);
    value["accessToken"] = accessToken;
    value["refreshToken"] = refreshToken;
    return value;
}

Json::Value AppState::refreshTokens(const std::string &refreshToken) {
    auto user = userFromRefreshToken(refreshToken);
    if (!user.has_value()) {
        throw std::runtime_error("Refresh token invalide");
    }
    return issueTokens(user.value());
}

void AppState::logoutTokens(const std::string &accessToken, const std::string &refreshToken) {
    std::scoped_lock lock(mutex_);
    accessTokens_.erase(accessToken);
    refreshTokens_.erase(refreshToken);
}

Json::Value AppState::listUsersJson() const {
    std::scoped_lock lock(mutex_);
    Json::Value users(Json::arrayValue);
    for (const auto &[_, user] : users_) {
        users.append(toJson(user));
    }
    Json::Value payload(Json::objectValue);
    payload["users"] = users;
    return payload;
}

Json::Value AppState::listGroupsJson() const {
    std::scoped_lock lock(mutex_);
    Json::Value groups(Json::arrayValue);
    for (const auto &[_, group] : groups_) {
        groups.append(toJson(group, users_));
    }
    Json::Value payload(Json::objectValue);
    payload["groups"] = groups;
    return payload;
}

bool AppState::canManageElection(const User &actor, const Election &election) const {
    if (actor.role == Role::SuperAdmin) {
        return true;
    }
    if (actor.role != Role::VoteAdmin) {
        return false;
    }
    return std::find(election.assignedAdminIds.begin(), election.assignedAdminIds.end(), actor.id) !=
           election.assignedAdminIds.end();
}

bool AppState::isUserEligibleForElection(const Election &election, const User &user) const {
    if (!election.eligibleVoterIds.empty()) {
        return election.eligibleVoterIds.contains(user.id);
    }
    if (std::find(election.participantUserIds.begin(), election.participantUserIds.end(), user.id) !=
        election.participantUserIds.end()) {
        return true;
    }
    for (const auto &groupId : election.participantGroupIds) {
        const auto groupFound = groups_.find(groupId);
        if (groupFound == groups_.end()) {
            continue;
        }
        if (std::find(groupFound->second.memberIds.begin(), groupFound->second.memberIds.end(), user.id) !=
            groupFound->second.memberIds.end()) {
            return true;
        }
    }
    return false;
}

Json::Value AppState::listElectionsJson(const User &viewer) const {
    std::scoped_lock lock(mutex_);
    Json::Value elections(Json::arrayValue);
    for (const auto &[_, election] : elections_) {
        if (viewer.role == Role::SuperAdmin || canManageElection(viewer, election)) {
            elections.append(toElectionJson(election, users_, groups_, false));
        }
    }
    Json::Value payload(Json::objectValue);
    payload["elections"] = elections;
    return payload;
}

Json::Value AppState::listMyElectionsJson(const User &user) const {
    std::scoped_lock lock(mutex_);
    Json::Value elections(Json::arrayValue);
    for (const auto &[_, election] : elections_) {
        bool inParticipantGroup = false;
        for (const auto &groupId : election.participantGroupIds) {
            const auto groupFound = groups_.find(groupId);
            if (groupFound != groups_.end() &&
                std::find(groupFound->second.memberIds.begin(), groupFound->second.memberIds.end(), user.id) !=
                    groupFound->second.memberIds.end()) {
                inParticipantGroup = true;
                break;
            }
        }
        if (election.eligibleVoterIds.contains(user.id) || inParticipantGroup ||
            std::find(election.participantUserIds.begin(), election.participantUserIds.end(), user.id) !=
                election.participantUserIds.end()) {
            elections.append(toElectionJson(election, users_, groups_, false));
        }
    }
    Json::Value payload(Json::objectValue);
    payload["elections"] = elections;
    return payload;
}

Json::Value AppState::createUser(const Json::Value &payload) {
    std::scoped_lock lock(mutex_);
    User user;
    user.id = uuid();
    user.email = payload.get("email", "").asString();
    user.displayName = payload.get("displayName", "").asString();
    user.role = roleFromString(payload.get("role", "voter").asString());
    user.active = payload.get("active", true).asBool();
    user.passwordHash = hashPassword(payload.get("password", "password123").asString());
    users_[user.id] = user;

    Json::Value response(Json::objectValue);
    response["user"] = toJson(user);
    return response;
}

Json::Value AppState::updateUser(const std::string &userId, const Json::Value &payload) {
    std::scoped_lock lock(mutex_);
    auto found = users_.find(userId);
    if (found == users_.end()) {
        throw std::runtime_error("Utilisateur introuvable");
    }
    found->second.displayName = payload.get("displayName", found->second.displayName).asString();
    found->second.email = payload.get("email", found->second.email).asString();
    found->second.active = payload.get("active", found->second.active).asBool();
    if (payload.isMember("role")) {
        found->second.role = roleFromString(payload["role"].asString());
    }
    Json::Value response(Json::objectValue);
    response["user"] = toJson(found->second);
    return response;
}

Json::Value AppState::importUsersFromCsv(const std::string &csv) {
    std::scoped_lock lock(mutex_);
    std::stringstream stream(csv);
    std::string line;
    bool skipHeader = true;
    Json::Value imported(Json::arrayValue);
    while (std::getline(stream, line)) {
        if (line.empty()) {
            continue;
        }
        if (skipHeader) {
            skipHeader = false;
            continue;
        }
        std::stringstream lineStream(line);
        std::string email;
        std::string displayName;
        std::string role;
        std::string password;
        std::getline(lineStream, email, ',');
        std::getline(lineStream, displayName, ',');
        std::getline(lineStream, role, ',');
        std::getline(lineStream, password, ',');

        User user;
        user.id = uuid();
        user.email = email;
        user.displayName = displayName;
        user.role = roleFromString(role);
        user.passwordHash = hashPassword(password.empty() ? "password123" : password);
        users_[user.id] = user;
        imported.append(toJson(user));
    }
    Json::Value payload(Json::objectValue);
    payload["imported"] = imported;
    return payload;
}

Json::Value AppState::createGroup(const Json::Value &payload) {
    std::scoped_lock lock(mutex_);
    Group group;
    group.id = uuid();
    group.name = payload.get("name", "").asString();
    group.description = payload.get("description", "").asString();
    groups_[group.id] = group;

    Json::Value response(Json::objectValue);
    response["group"] = toJson(group, users_);
    return response;
}

Json::Value AppState::updateGroup(const std::string &groupId, const Json::Value &payload) {
    std::scoped_lock lock(mutex_);
    auto found = groups_.find(groupId);
    if (found == groups_.end()) {
        throw std::runtime_error("Groupe introuvable");
    }
    found->second.name = payload.get("name", found->second.name).asString();
    found->second.description = payload.get("description", found->second.description).asString();
    Json::Value response(Json::objectValue);
    response["group"] = toJson(found->second, users_);
    return response;
}

Json::Value AppState::addGroupMembers(const std::string &groupId, const std::vector<std::string> &userIds) {
    std::scoped_lock lock(mutex_);
    auto found = groups_.find(groupId);
    if (found == groups_.end()) {
        throw std::runtime_error("Groupe introuvable");
    }
    for (const auto &userId : userIds) {
        if (users_.contains(userId) &&
            std::find(found->second.memberIds.begin(), found->second.memberIds.end(), userId) ==
                found->second.memberIds.end()) {
            found->second.memberIds.push_back(userId);
        }
    }
    Json::Value response(Json::objectValue);
    response["group"] = toJson(found->second, users_);
    return response;
}

Json::Value AppState::removeGroupMember(const std::string &groupId, const std::string &userId) {
    std::scoped_lock lock(mutex_);
    auto found = groups_.find(groupId);
    if (found == groups_.end()) {
        throw std::runtime_error("Groupe introuvable");
    }
    auto &members = found->second.memberIds;
    members.erase(std::remove(members.begin(), members.end(), userId), members.end());
    Json::Value response(Json::objectValue);
    response["group"] = toJson(found->second, users_);
    return response;
}

void AppState::ensureElectionLinks(Election &election) {
    if (election.voteLinkSlug.empty()) {
        election.voteLinkSlug = slug();
    }
    if (election.resultsLinkSlug.empty()) {
        election.resultsLinkSlug = slug();
    }
}

void AppState::hydrateElection(Election &target, const Json::Value &payload) {
    target.name = payload.get("name", target.name).asString();
    target.description = payload.get("description", target.description).asString();
    target.imageUrl = payload.get("imageUrl", target.imageUrl).asString();

    if (payload.isMember("status")) {
        target.status = statusFromString(payload["status"].asString());
    }
    if (payload.isMember("opensAt")) {
        const auto value = payload["opensAt"].asString();
        target.opensAt = value.empty() ? std::nullopt : std::make_optional(value);
    }
    if (payload.isMember("closesAt")) {
        const auto value = payload["closesAt"].asString();
        target.closesAt = value.empty() ? std::nullopt : std::make_optional(value);
    }
    if (payload.isMember("resultsVisibleFrom")) {
        const auto value = payload["resultsVisibleFrom"].asString();
        target.resultsVisibleFrom = value.empty() ? std::nullopt : std::make_optional(value);
    }
    if (payload.isMember("resultsVisibleUntil")) {
        const auto value = payload["resultsVisibleUntil"].asString();
        target.resultsVisibleUntil = value.empty() ? std::nullopt : std::make_optional(value);
    }
    if (payload.isMember("assignedAdmins")) {
        target.assignedAdminIds = toVector(parseIds(payload["assignedAdmins"]));
    }
    if (payload.isMember("participantUsers")) {
        target.participantUserIds = toVector(parseIds(payload["participantUsers"]));
    }
    if (payload.isMember("participantGroups")) {
        target.participantGroupIds = toVector(parseIds(payload["participantGroups"]));
    }
    if (payload.isMember("categories") && payload["categories"].isArray()) {
        target.categories.clear();
        for (const auto &categoryValue : payload["categories"]) {
            ElectionCategory category;
            category.id = categoryValue.get("id", "").asString();
            if (category.id.empty()) {
                category.id = uuid();
            }
            category.name = categoryValue.get("name", "").asString();
            category.description = categoryValue.get("description", "").asString();
            category.imageUrl = categoryValue.get("imageUrl", "").asString();
            if (categoryValue.isMember("nominees")) {
                for (const auto &nomineeValue : categoryValue["nominees"]) {
                    Nominee nominee;
                    nominee.id = nomineeValue.get("id", "").asString();
                    if (nominee.id.empty()) {
                        nominee.id = uuid();
                    }
                    nominee.name = nomineeValue.get("name", "").asString();
                    nominee.description = nomineeValue.get("description", "").asString();
                    nominee.imageUrl = nomineeValue.get("imageUrl", "").asString();
                    category.nominees.push_back(nominee);
                }
            }
            target.categories.push_back(category);
        }
    }
    ensureElectionLinks(target);
}

void AppState::freezeEligibleVoters(Election &election) {
    election.eligibleVoterIds.clear();
    for (const auto &userId : election.participantUserIds) {
        election.eligibleVoterIds.insert(userId);
    }
    for (const auto &groupId : election.participantGroupIds) {
        const auto found = groups_.find(groupId);
        if (found == groups_.end()) {
            continue;
        }
        for (const auto &memberId : found->second.memberIds) {
            election.eligibleVoterIds.insert(memberId);
        }
    }
}

Json::Value AppState::upsertElection(const Json::Value &payload) {
    std::scoped_lock lock(mutex_);
    Election election;
    election.id = payload.get("id", "").asString();
    if (election.id.empty()) {
        election.id = uuid();
    }
    hydrateElection(election, payload);
    elections_[election.id] = election;

    Json::Value response(Json::objectValue);
    response["election"] = toElectionJson(election, users_, groups_, true);
    return response;
}

Json::Value AppState::updateElection(const std::string &electionId, const Json::Value &payload, const User &actor) {
    std::scoped_lock lock(mutex_);
    auto found = elections_.find(electionId);
    if (found == elections_.end()) {
        throw std::runtime_error("Vote introuvable");
    }
    if (!canManageElection(actor, found->second)) {
        throw std::runtime_error("Accès refusé");
    }
    hydrateElection(found->second, payload);
    Json::Value response(Json::objectValue);
    response["election"] = toElectionJson(found->second, users_, groups_, true);
    return response;
}

Json::Value AppState::transitionElection(const std::string &electionId, ElectionStatus status, const User &actor) {
    std::scoped_lock lock(mutex_);
    auto found = elections_.find(electionId);
    if (found == elections_.end()) {
        throw std::runtime_error("Vote introuvable");
    }
    if (!canManageElection(actor, found->second)) {
        throw std::runtime_error("Accès refusé");
    }
    found->second.status = status;
    if (status == ElectionStatus::Open) {
        freezeEligibleVoters(found->second);
    }
    Json::Value response(Json::objectValue);
    response["election"] = toElectionJson(found->second, users_, groups_, true);
    return response;
}

bool AppState::deleteElection(const std::string &electionId, const User &actor) {
    std::scoped_lock lock(mutex_);
    auto found = elections_.find(electionId);
    if (found == elections_.end()) {
        return false;
    }
    if (!canManageElection(actor, found->second)) {
        throw std::runtime_error("Accès refusé");
    }
    if (found->second.status == ElectionStatus::Open) {
        throw std::runtime_error("Un vote ouvert ne peut pas être supprimé");
    }
    const auto targetElectionId = found->second.id;
    for (auto ballotIt = ballots_.begin(); ballotIt != ballots_.end();) {
        if (ballotIt->second.electionId == targetElectionId) {
            ballotIt = ballots_.erase(ballotIt);
            continue;
        }
        ++ballotIt;
    }
    elections_.erase(found);
    return true;
}

Json::Value AppState::getElectionDetailJson(const std::string &electionId, const User &actor) const {
    std::scoped_lock lock(mutex_);
    const auto found = elections_.find(electionId);
    if (found == elections_.end()) {
        throw std::runtime_error("Vote introuvable");
    }
    if (!(actor.role == Role::SuperAdmin || canManageElection(actor, found->second))) {
        throw std::runtime_error("Accès refusé");
    }
    Json::Value payload(Json::objectValue);
    payload["election"] = toElectionJson(found->second, users_, groups_, true);
    return payload;
}

Json::Value AppState::getVoteJson(const std::string &slugValue, const User &user) const {
    std::scoped_lock lock(mutex_);
    const auto found = std::find_if(elections_.begin(), elections_.end(), [&](const auto &entry) {
        return entry.second.voteLinkSlug == slugValue;
    });
    if (found == elections_.end()) {
        throw std::runtime_error("Vote introuvable");
    }
    const auto &election = found->second;
    if (election.status != ElectionStatus::Open) {
        throw std::runtime_error("Le vote n'est pas ouvert");
    }
    if (!isUserEligibleForElection(election, user)) {
        throw std::runtime_error("Vous n'êtes pas éligible à ce vote");
    }
    bool alreadySubmitted = false;
    for (const auto &[_, ballot] : ballots_) {
        if (ballot.electionId == election.id && ballot.userId == user.id) {
            alreadySubmitted = true;
            break;
        }
    }
    Json::Value payload(Json::objectValue);
    payload["election"] = toElectionJson(election, users_, groups_, true);
    payload["alreadySubmitted"] = alreadySubmitted;
    return payload;
}

Json::Value AppState::submitVote(const std::string &slugValue, const User &user, const Json::Value &payload) {
    std::scoped_lock lock(mutex_);
    auto found = std::find_if(elections_.begin(), elections_.end(), [&](const auto &entry) {
        return entry.second.voteLinkSlug == slugValue;
    });
    if (found == elections_.end()) {
        throw std::runtime_error("Vote introuvable");
    }
    auto &election = found->second;
    if (election.status != ElectionStatus::Open) {
        throw std::runtime_error("Le vote n'est pas ouvert");
    }
    if (!isUserEligibleForElection(election, user)) {
        throw std::runtime_error("Vous n'êtes pas éligible à ce vote");
    }
    for (const auto &[_, ballot] : ballots_) {
        if (ballot.electionId == election.id && ballot.userId == user.id) {
            throw std::runtime_error("Vote déjà soumis");
        }
    }

    Ballot ballot;
    ballot.id = uuid();
    ballot.electionId = election.id;
    ballot.userId = user.id;
    ballot.submittedAt = nowIso();

    if (!payload.isMember("selections") || !payload["selections"].isObject()) {
        throw std::runtime_error("Sélections invalides");
    }

    const auto &selections = payload["selections"];
    for (const auto &category : election.categories) {
        if (!selections.isMember(category.id)) {
            throw std::runtime_error("Chaque catégorie doit recevoir un choix");
        }
        const auto nomineeId = selections[category.id].asString();
        const auto nomineeFound = std::find_if(category.nominees.begin(), category.nominees.end(), [&](const Nominee &nominee) {
            return nominee.id == nomineeId;
        });
        if (nomineeFound == category.nominees.end()) {
            throw std::runtime_error("Nominé invalide");
        }
        ballot.selections[category.id] = nomineeId;
    }
    ballots_[ballot.id] = ballot;

    Json::Value response(Json::objectValue);
    response["success"] = true;
    return response;
}

Json::Value AppState::getResultsJson(const std::string &slugValue) const {
    std::scoped_lock lock(mutex_);
    const auto found = std::find_if(elections_.begin(), elections_.end(), [&](const auto &entry) {
        return entry.second.resultsLinkSlug == slugValue;
    });
    if (found == elections_.end()) {
        throw std::runtime_error("Résultats introuvables");
    }

    const auto &election = found->second;
    Json::Value response(Json::objectValue);
    response["electionId"] = election.id;
    response["electionName"] = election.name;

    if (!resultsVisible(election)) {
        response["visible"] = false;
        response["reason"] = "Les résultats ne sont pas encore publics.";
        response["categories"] = Json::Value(Json::arrayValue);
        return response;
    }

    response["visible"] = true;
    Json::Value categories(Json::arrayValue);
    for (const auto &category : election.categories) {
        Json::Value categoryValue(Json::objectValue);
        categoryValue["categoryId"] = category.id;
        categoryValue["categoryName"] = category.name;
        categoryValue["categoryImageUrl"] = category.imageUrl;
        int totalVotes = 0;
        std::unordered_map<std::string, int> counts;
        for (const auto &[_, ballot] : ballots_) {
            if (ballot.electionId != election.id) {
                continue;
            }
            const auto match = ballot.selections.find(category.id);
            if (match == ballot.selections.end()) {
                continue;
            }
            ++counts[match->second];
            ++totalVotes;
        }
        categoryValue["totalVotes"] = totalVotes;
        Json::Value nominees(Json::arrayValue);
        for (const auto &nominee : category.nominees) {
            Json::Value nomineeValue(Json::objectValue);
            nomineeValue["nomineeId"] = nominee.id;
            nomineeValue["nomineeName"] = nominee.name;
            nomineeValue["votes"] = counts[nominee.id];
            nomineeValue["imageUrl"] = nominee.imageUrl;
            nominees.append(nomineeValue);
        }
        categoryValue["nominees"] = nominees;
        categories.append(categoryValue);
    }
    response["categories"] = categories;
    return response;
}

Json::Value AppState::uploadAsset(const std::string &fileName, const std::string &base64Data) {
    fs::create_directories("storage/uploads");
    const auto safeName = sanitizeFileName(fileName);
    const auto path = fs::path("storage/uploads") / (slug() + "_" + safeName);
    std::ofstream output(path, std::ios::binary);
    const auto decoded = decodeBase64Payload(base64Data);
    output.write(decoded.data(), static_cast<std::streamsize>(decoded.size()));
    output.close();

    Json::Value response(Json::objectValue);
    response["url"] = "/uploads/" + path.filename().string();
    return response;
}

void AppState::seed() {
    User superAdmin{uuid(), "superadmin@endorium.dev", "Super Admin", hashPassword("password123"), Role::SuperAdmin, true};
    User voteAdmin{uuid(), "voteadmin@endorium.dev", "Vote Manager", hashPassword("password123"), Role::VoteAdmin, true};
    User voter{uuid(), "voter@endorium.dev", "Alice Martin", hashPassword("password123"), Role::Voter, true};
    User voter2{uuid(), "voter2@endorium.dev", "Benoit Leroy", hashPassword("password123"), Role::Voter, true};

    users_[superAdmin.id] = superAdmin;
    users_[voteAdmin.id] = voteAdmin;
    users_[voter.id] = voter;
    users_[voter2.id] = voter2;

    Group team;
    team.id = uuid();
    team.name = "Equipe Cinema";
    team.description = "Groupe de démonstration pour le MVP";
    team.memberIds = {voter.id, voter2.id};
    groups_[team.id] = team;

    Election demo;
    demo.id = uuid();
    demo.name = "Endorium Awards 2026";
    demo.description = "Scrutin de démonstration avec catégories et résultats publics.";
    demo.status = ElectionStatus::Open;
    demo.assignedAdminIds = {voteAdmin.id};
    demo.participantGroupIds = {team.id};
    demo.opensAt = "2026-03-30T09:00";
    demo.closesAt = "2026-04-05T18:00";
    demo.resultsVisibleFrom = "2026-04-01T09:00";
    demo.resultsVisibleUntil = "2026-05-01T18:00";
    ensureElectionLinks(demo);

    ElectionCategory actor;
    actor.id = uuid();
    actor.name = "Meilleur acteur";
    actor.nominees = {
        Nominee{uuid(), "Tom Verne", "Performance dramatique", ""},
        Nominee{uuid(), "Leo Garnier", "Rôle principal", ""},
        Nominee{uuid(), "Sam Bellion", "Révélation", ""}
    };
    demo.categories.push_back(actor);

    ElectionCategory soundtrack;
    soundtrack.id = uuid();
    soundtrack.name = "Meilleure bande originale";
    soundtrack.nominees = {
        Nominee{uuid(), "Blue Nebula", "Ambiance futuriste", ""},
        Nominee{uuid(), "Glass Nights", "Compo orchestrale", ""}
    };
    demo.categories.push_back(soundtrack);
    freezeEligibleVoters(demo);

    elections_[demo.id] = demo;
}

}  // namespace endorium
