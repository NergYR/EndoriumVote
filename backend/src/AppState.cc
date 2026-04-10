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
#include <sqlite3.h>

namespace fs = std::filesystem;

namespace endorium {

namespace {

std::string trimCopy(const std::string &value) {
    const auto begin = value.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) {
        return {};
    }
    const auto end = value.find_last_not_of(" \t\r\n");
    return value.substr(begin, end - begin + 1);
}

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

std::optional<std::string> optionalStringFromJson(const Json::Value &value, const char *key) {
    if (!value.isMember(key)) {
        return std::nullopt;
    }
    const auto raw = value[key].asString();
    if (raw.empty()) {
        return std::nullopt;
    }
    return raw;
}

Json::Value serializeUserState(const User &user) {
    Json::Value value(Json::objectValue);
    value["id"] = user.id;
    value["email"] = user.email;
    value["displayName"] = user.displayName;
    value["passwordHash"] = user.passwordHash;
    value["role"] = roleToString(user.role);
    value["active"] = user.active;
    value["mustChangePassword"] = user.mustChangePassword;
    return value;
}

User deserializeUserState(const Json::Value &value) {
    User user;
    user.id = value.get("id", "").asString();
    user.email = value.get("email", "").asString();
    user.displayName = value.get("displayName", "").asString();
    user.passwordHash = value.get("passwordHash", "").asString();
    user.role = roleFromString(value.get("role", "voter").asString());
    user.active = value.get("active", true).asBool();
    user.mustChangePassword = value.get("mustChangePassword", false).asBool();
    return user;
}

Json::Value serializeGroupState(const Group &group) {
    Json::Value value(Json::objectValue);
    value["id"] = group.id;
    value["name"] = group.name;
    value["description"] = group.description;
    Json::Value memberIds(Json::arrayValue);
    for (const auto &memberId : group.memberIds) {
        memberIds.append(memberId);
    }
    value["memberIds"] = memberIds;
    return value;
}

Group deserializeGroupState(const Json::Value &value) {
    Group group;
    group.id = value.get("id", "").asString();
    group.name = value.get("name", "").asString();
    group.description = value.get("description", "").asString();
    if (value.isMember("memberIds") && value["memberIds"].isArray()) {
        group.memberIds = toVector(value["memberIds"]);
    }
    return group;
}

Json::Value serializeNomineeState(const Nominee &nominee) {
    Json::Value value(Json::objectValue);
    value["id"] = nominee.id;
    value["name"] = nominee.name;
    value["description"] = nominee.description;
    value["imageUrl"] = nominee.imageUrl;
    return value;
}

Nominee deserializeNomineeState(const Json::Value &value) {
    Nominee nominee;
    nominee.id = value.get("id", "").asString();
    nominee.name = value.get("name", "").asString();
    nominee.description = value.get("description", "").asString();
    nominee.imageUrl = value.get("imageUrl", "").asString();
    return nominee;
}

Json::Value serializeCategoryState(const ElectionCategory &category) {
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
        nominees.append(serializeNomineeState(nominee));
    }
    value["nominees"] = nominees;
    return value;
}

ElectionCategory deserializeCategoryState(const Json::Value &value) {
    ElectionCategory category;
    category.id = value.get("id", "").asString();
    category.name = value.get("name", "").asString();
    category.description = value.get("description", "").asString();
    category.imageUrl = value.get("imageUrl", "").asString();
    if (value.isMember("excludedVoterIds") && value["excludedVoterIds"].isArray()) {
        category.excludedVoterIds = toVector(value["excludedVoterIds"]);
    }
    if (value.isMember("nominees") && value["nominees"].isArray()) {
        for (const auto &nomineeValue : value["nominees"]) {
            category.nominees.push_back(deserializeNomineeState(nomineeValue));
        }
    }
    return category;
}

Json::Value serializeElectionState(const Election &election) {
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

    Json::Value assignedAdmins(Json::arrayValue);
    for (const auto &adminId : election.assignedAdminIds) {
        assignedAdmins.append(adminId);
    }
    value["assignedAdminIds"] = assignedAdmins;

    Json::Value participantUsers(Json::arrayValue);
    for (const auto &userId : election.participantUserIds) {
        participantUsers.append(userId);
    }
    value["participantUserIds"] = participantUsers;

    Json::Value participantGroups(Json::arrayValue);
    for (const auto &groupId : election.participantGroupIds) {
        participantGroups.append(groupId);
    }
    value["participantGroupIds"] = participantGroups;

    Json::Value eligibleVoters(Json::arrayValue);
    for (const auto &userId : election.eligibleVoterIds) {
        eligibleVoters.append(userId);
    }
    value["eligibleVoterIds"] = eligibleVoters;

    Json::Value categories(Json::arrayValue);
    for (const auto &category : election.categories) {
        categories.append(serializeCategoryState(category));
    }
    value["categories"] = categories;
    return value;
}

Election deserializeElectionState(const Json::Value &value) {
    Election election;
    election.id = value.get("id", "").asString();
    election.name = value.get("name", "").asString();
    election.description = value.get("description", "").asString();
    election.status = statusFromString(value.get("status", "draft").asString());
    election.imageUrl = value.get("imageUrl", "").asString();
    election.opensAt = optionalStringFromJson(value, "opensAt");
    election.closesAt = optionalStringFromJson(value, "closesAt");
    election.resultsVisibleFrom = optionalStringFromJson(value, "resultsVisibleFrom");
    election.resultsVisibleUntil = optionalStringFromJson(value, "resultsVisibleUntil");
    election.voteLinkSlug = value.get("voteLinkSlug", "").asString();
    election.resultsLinkSlug = value.get("resultsLinkSlug", "").asString();
    if (value.isMember("assignedAdminIds") && value["assignedAdminIds"].isArray()) {
        election.assignedAdminIds = toVector(value["assignedAdminIds"]);
    }
    if (value.isMember("participantUserIds") && value["participantUserIds"].isArray()) {
        election.participantUserIds = toVector(value["participantUserIds"]);
    }
    if (value.isMember("participantGroupIds") && value["participantGroupIds"].isArray()) {
        election.participantGroupIds = toVector(value["participantGroupIds"]);
    }
    if (value.isMember("eligibleVoterIds") && value["eligibleVoterIds"].isArray()) {
        for (const auto &userId : value["eligibleVoterIds"]) {
            election.eligibleVoterIds.insert(userId.asString());
        }
    }
    if (value.isMember("categories") && value["categories"].isArray()) {
        for (const auto &categoryValue : value["categories"]) {
            election.categories.push_back(deserializeCategoryState(categoryValue));
        }
    }
    return election;
}

Json::Value serializeBallotState(const Ballot &ballot) {
    Json::Value value(Json::objectValue);
    value["id"] = ballot.id;
    value["electionId"] = ballot.electionId;
    value["userId"] = ballot.userId;
    value["submittedAt"] = ballot.submittedAt;
    Json::Value selections(Json::objectValue);
    for (const auto &[categoryId, nomineeId] : ballot.selections) {
        selections[categoryId] = nomineeId;
    }
    value["selections"] = selections;
    return value;
}

Ballot deserializeBallotState(const Json::Value &value) {
    Ballot ballot;
    ballot.id = value.get("id", "").asString();
    ballot.electionId = value.get("electionId", "").asString();
    ballot.userId = value.get("userId", "").asString();
    ballot.submittedAt = value.get("submittedAt", "").asString();
    if (value.isMember("selections") && value["selections"].isObject()) {
        for (const auto &categoryId : value["selections"].getMemberNames()) {
            ballot.selections[categoryId] = value["selections"][categoryId].asString();
        }
    }
    return ballot;
}

void executeSql(sqlite3 *database, const char *sql) {
    char *errorMessage = nullptr;
    const auto result = sqlite3_exec(database, sql, nullptr, nullptr, &errorMessage);
    if (result != SQLITE_OK) {
        std::string message = errorMessage ? errorMessage : "Erreur SQLite";
        sqlite3_free(errorMessage);
        throw std::runtime_error(message);
    }
}

void bindText(sqlite3_stmt *statement, int index, const std::string &value) {
    if (sqlite3_bind_text(statement, index, value.c_str(), -1, SQLITE_TRANSIENT) != SQLITE_OK) {
        throw std::runtime_error("Impossible de lier une valeur SQLite");
    }
}

void bindOptionalText(sqlite3_stmt *statement, int index, const std::optional<std::string> &value) {
    const auto result = value.has_value() ? sqlite3_bind_text(statement, index, value->c_str(), -1, SQLITE_TRANSIENT)
                                          : sqlite3_bind_null(statement, index);
    if (result != SQLITE_OK) {
        throw std::runtime_error("Impossible de lier une valeur SQLite optionnelle");
    }
}

void stepDone(sqlite3_stmt *statement) {
    if (sqlite3_step(statement) != SQLITE_DONE) {
        throw std::runtime_error(sqlite3_errmsg(sqlite3_db_handle(statement)));
    }
}

std::string columnText(sqlite3_stmt *statement, int index) {
    const auto *value = sqlite3_column_text(statement, index);
    return value ? reinterpret_cast<const char *>(value) : "";
}

std::optional<std::string> columnOptionalText(sqlite3_stmt *statement, int index) {
    if (sqlite3_column_type(statement, index) == SQLITE_NULL) {
        return std::nullopt;
    }
    return columnText(statement, index);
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

bool isElectionOpenForVoting(const Election &election) {
    if (election.status == ElectionStatus::Closed || election.status == ElectionStatus::Archived) {
        return false;
    }

    const auto now = AppState::nowIso();
    if (election.opensAt.has_value() && now < election.opensAt.value()) {
        return false;
    }
    if (election.closesAt.has_value() && now > election.closesAt.value()) {
        return false;
    }

    if (election.status == ElectionStatus::Open) {
        return true;
    }

    return election.opensAt.has_value() || election.closesAt.has_value();
}

bool isUserExcludedFromCategory(const ElectionCategory &category, const User &user) {
    return std::find(category.excludedVoterIds.begin(), category.excludedVoterIds.end(), user.id) !=
           category.excludedVoterIds.end();
}

bool requiresInitialPasswordChange(Role role) {
    return role == Role::SuperAdmin || role == Role::VoteAdmin;
}

}  // namespace

AppState::AppState() {
    loadState();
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

std::string AppState::dataFilePath() {
    return "storage/endorium-vote.db";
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

Json::Value AppState::changePassword(const User &user, const std::string &currentPassword, const std::string &newPassword) {
    std::scoped_lock lock(mutex_);
    auto found = users_.find(user.id);
    if (found == users_.end()) {
        throw std::runtime_error("Utilisateur introuvable");
    }
    if (found->second.passwordHash != hashPassword(currentPassword)) {
        throw std::runtime_error("Mot de passe actuel invalide");
    }
    if (trimCopy(newPassword).size() < 10) {
        throw std::runtime_error("Le nouveau mot de passe doit contenir au moins 10 caractères");
    }
    found->second.passwordHash = hashPassword(newPassword);
    found->second.mustChangePassword = false;
    saveStateUnlocked();

    Json::Value response(Json::objectValue);
    response["user"] = toJson(found->second);
    return response;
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

void AppState::validateElection(const Election &election) const {
    if (trimCopy(election.name).empty()) {
        throw std::runtime_error("Le vote doit avoir un nom");
    }

    if (election.assignedAdminIds.empty()) {
        throw std::runtime_error("Au moins un administrateur doit être assigné");
    }

    for (const auto &adminId : election.assignedAdminIds) {
        const auto userFound = users_.find(adminId);
        if (userFound == users_.end()) {
            throw std::runtime_error("Un administrateur assigné est introuvable");
        }
        if (!userFound->second.active) {
            throw std::runtime_error("Un administrateur assigné est inactif");
        }
        if (userFound->second.role != Role::SuperAdmin && userFound->second.role != Role::VoteAdmin) {
            throw std::runtime_error("Les administrateurs assignés doivent avoir un rôle admin");
        }
    }

    if (election.participantUserIds.empty() && election.participantGroupIds.empty()) {
        throw std::runtime_error("Le vote doit cibler au moins un participant ou un groupe");
    }

    for (const auto &userId : election.participantUserIds) {
        const auto userFound = users_.find(userId);
        if (userFound == users_.end()) {
            throw std::runtime_error("Un participant utilisateur est introuvable");
        }
        if (!userFound->second.active) {
            throw std::runtime_error("Un participant utilisateur est inactif");
        }
    }

    for (const auto &groupId : election.participantGroupIds) {
        if (!groups_.contains(groupId)) {
            throw std::runtime_error("Un groupe participant est introuvable");
        }
    }

    if (election.categories.empty()) {
        throw std::runtime_error("Le vote doit contenir au moins une catégorie");
    }

    for (const auto &category : election.categories) {
        if (trimCopy(category.name).empty()) {
            throw std::runtime_error("Chaque catégorie doit avoir un nom");
        }
        for (const auto &userId : category.excludedVoterIds) {
            const auto userFound = users_.find(userId);
            if (userFound == users_.end()) {
                throw std::runtime_error("Un votant exclu d'une catégorie est introuvable");
            }
            if (userFound->second.role != Role::Voter) {
                throw std::runtime_error("Seuls les votants peuvent être exclus d'une catégorie");
            }
        }
        if (category.nominees.empty()) {
            throw std::runtime_error("Chaque catégorie doit contenir au moins un nominé");
        }
        for (const auto &nominee : category.nominees) {
            if (trimCopy(nominee.name).empty()) {
                throw std::runtime_error("Chaque nominé doit avoir un nom");
            }
        }
    }

    if (election.opensAt.has_value() && election.closesAt.has_value() && election.opensAt.value() > election.closesAt.value()) {
        throw std::runtime_error("La date d'ouverture doit être antérieure a la date de clôture");
    }

    if (election.resultsVisibleFrom.has_value() && election.resultsVisibleUntil.has_value() &&
        election.resultsVisibleFrom.value() > election.resultsVisibleUntil.value()) {
        throw std::runtime_error("La période de visibilité des résultats est invalide");
    }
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
    user.mustChangePassword = requiresInitialPasswordChange(user.role);
    users_[user.id] = user;
    saveStateUnlocked();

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
    const auto previousRole = found->second.role;
    found->second.displayName = payload.get("displayName", found->second.displayName).asString();
    found->second.email = payload.get("email", found->second.email).asString();
    found->second.active = payload.get("active", found->second.active).asBool();
    if (payload.isMember("role")) {
        found->second.role = roleFromString(payload["role"].asString());
    }
    if (payload.isMember("active")) {
        found->second.active = payload["active"].asBool();
    }
    if (!requiresInitialPasswordChange(previousRole) && requiresInitialPasswordChange(found->second.role)) {
        found->second.mustChangePassword = true;
    } else if (!requiresInitialPasswordChange(found->second.role)) {
        found->second.mustChangePassword = false;
    }
    saveStateUnlocked();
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
        user.mustChangePassword = requiresInitialPasswordChange(user.role);
        users_[user.id] = user;
        imported.append(toJson(user));
    }
    saveStateUnlocked();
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
    saveStateUnlocked();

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
    saveStateUnlocked();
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
    saveStateUnlocked();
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
    saveStateUnlocked();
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
            if (categoryValue.isMember("excludedVoterIds") && categoryValue["excludedVoterIds"].isArray()) {
                category.excludedVoterIds = toVector(categoryValue["excludedVoterIds"]);
            }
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
    validateElection(election);
    if (election.status == ElectionStatus::Open) {
        freezeEligibleVoters(election);
        if (election.eligibleVoterIds.empty()) {
            throw std::runtime_error("Impossible d'ouvrir un vote sans électeur éligible");
        }
    }
    elections_[election.id] = election;
    saveStateUnlocked();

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
    validateElection(found->second);
    if (found->second.status == ElectionStatus::Open) {
        freezeEligibleVoters(found->second);
        if (found->second.eligibleVoterIds.empty()) {
            throw std::runtime_error("Impossible d'ouvrir un vote sans électeur éligible");
        }
    }
    saveStateUnlocked();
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
        if (found->second.eligibleVoterIds.empty()) {
            throw std::runtime_error("Impossible d'ouvrir un vote sans électeur éligible");
        }
    }
    saveStateUnlocked();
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
    saveStateUnlocked();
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
    if (!isElectionOpenForVoting(election)) {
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
    auto visibleElection = election;
    visibleElection.categories.clear();
    for (const auto &category : election.categories) {
        if (!isUserExcludedFromCategory(category, user)) {
            visibleElection.categories.push_back(category);
        }
    }
    payload["election"] = toElectionJson(visibleElection, users_, groups_, true);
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
    if (!isElectionOpenForVoting(election)) {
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
        if (isUserExcludedFromCategory(category, user)) {
            continue;
        }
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
    saveStateUnlocked();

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

void AppState::loadState() {
    std::scoped_lock lock(mutex_);
    users_.clear();
    groups_.clear();
    elections_.clear();
    ballots_.clear();

    fs::create_directories("storage");
    sqlite3 *database = nullptr;
    if (sqlite3_open(dataFilePath().c_str(), &database) != SQLITE_OK) {
        const std::string message = database ? sqlite3_errmsg(database) : "Impossible d'ouvrir la base SQLite";
        if (database) {
            sqlite3_close(database);
        }
        throw std::runtime_error(message);
    }

    try {
        executeSql(database, "PRAGMA foreign_keys = ON;");
        executeSql(
            database,
            "CREATE TABLE IF NOT EXISTS users ("
            "id TEXT PRIMARY KEY,"
            "email TEXT NOT NULL UNIQUE,"
            "display_name TEXT NOT NULL,"
            "password_hash TEXT NOT NULL,"
            "role TEXT NOT NULL,"
            "active INTEGER NOT NULL,"
            "must_change_password INTEGER NOT NULL"
            ");"
            "CREATE TABLE IF NOT EXISTS groups ("
            "id TEXT PRIMARY KEY,"
            "name TEXT NOT NULL,"
            "description TEXT NOT NULL DEFAULT ''"
            ");"
            "CREATE TABLE IF NOT EXISTS group_members ("
            "group_id TEXT NOT NULL,"
            "user_id TEXT NOT NULL,"
            "PRIMARY KEY (group_id, user_id),"
            "FOREIGN KEY(group_id) REFERENCES groups(id) ON DELETE CASCADE,"
            "FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE"
            ");"
            "CREATE TABLE IF NOT EXISTS elections ("
            "id TEXT PRIMARY KEY,"
            "name TEXT NOT NULL,"
            "description TEXT NOT NULL DEFAULT '',"
            "status TEXT NOT NULL,"
            "image_url TEXT NOT NULL DEFAULT '',"
            "opens_at TEXT,"
            "closes_at TEXT,"
            "results_visible_from TEXT,"
            "results_visible_until TEXT,"
            "vote_link_slug TEXT NOT NULL UNIQUE,"
            "results_link_slug TEXT NOT NULL UNIQUE"
            ");"
            "CREATE TABLE IF NOT EXISTS election_admins ("
            "election_id TEXT NOT NULL,"
            "user_id TEXT NOT NULL,"
            "PRIMARY KEY (election_id, user_id),"
            "FOREIGN KEY(election_id) REFERENCES elections(id) ON DELETE CASCADE,"
            "FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE"
            ");"
            "CREATE TABLE IF NOT EXISTS election_participant_users ("
            "election_id TEXT NOT NULL,"
            "user_id TEXT NOT NULL,"
            "PRIMARY KEY (election_id, user_id),"
            "FOREIGN KEY(election_id) REFERENCES elections(id) ON DELETE CASCADE,"
            "FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE"
            ");"
            "CREATE TABLE IF NOT EXISTS election_participant_groups ("
            "election_id TEXT NOT NULL,"
            "group_id TEXT NOT NULL,"
            "PRIMARY KEY (election_id, group_id),"
            "FOREIGN KEY(election_id) REFERENCES elections(id) ON DELETE CASCADE,"
            "FOREIGN KEY(group_id) REFERENCES groups(id) ON DELETE CASCADE"
            ");"
            "CREATE TABLE IF NOT EXISTS election_eligible_voters ("
            "election_id TEXT NOT NULL,"
            "user_id TEXT NOT NULL,"
            "PRIMARY KEY (election_id, user_id),"
            "FOREIGN KEY(election_id) REFERENCES elections(id) ON DELETE CASCADE,"
            "FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE"
            ");"
            "CREATE TABLE IF NOT EXISTS election_categories ("
            "id TEXT PRIMARY KEY,"
            "election_id TEXT NOT NULL,"
            "name TEXT NOT NULL,"
            "description TEXT NOT NULL DEFAULT '',"
            "image_url TEXT NOT NULL DEFAULT '',"
            "FOREIGN KEY(election_id) REFERENCES elections(id) ON DELETE CASCADE"
            ");"
            "CREATE TABLE IF NOT EXISTS category_excluded_voters ("
            "category_id TEXT NOT NULL,"
            "user_id TEXT NOT NULL,"
            "PRIMARY KEY (category_id, user_id),"
            "FOREIGN KEY(category_id) REFERENCES election_categories(id) ON DELETE CASCADE,"
            "FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE"
            ");"
            "CREATE TABLE IF NOT EXISTS nominees ("
            "id TEXT PRIMARY KEY,"
            "category_id TEXT NOT NULL,"
            "name TEXT NOT NULL,"
            "description TEXT NOT NULL DEFAULT '',"
            "image_url TEXT NOT NULL DEFAULT '',"
            "FOREIGN KEY(category_id) REFERENCES election_categories(id) ON DELETE CASCADE"
            ");"
            "CREATE TABLE IF NOT EXISTS ballots ("
            "id TEXT PRIMARY KEY,"
            "election_id TEXT NOT NULL,"
            "user_id TEXT NOT NULL,"
            "submitted_at TEXT NOT NULL,"
            "FOREIGN KEY(election_id) REFERENCES elections(id) ON DELETE CASCADE,"
            "FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE"
            ");"
            "CREATE TABLE IF NOT EXISTS ballot_choices ("
            "ballot_id TEXT NOT NULL,"
            "category_id TEXT NOT NULL,"
            "nominee_id TEXT NOT NULL,"
            "PRIMARY KEY (ballot_id, category_id),"
            "FOREIGN KEY(ballot_id) REFERENCES ballots(id) ON DELETE CASCADE,"
            "FOREIGN KEY(category_id) REFERENCES election_categories(id) ON DELETE CASCADE,"
            "FOREIGN KEY(nominee_id) REFERENCES nominees(id) ON DELETE CASCADE"
            ");");

        sqlite3_stmt *statement = nullptr;
        if (sqlite3_prepare_v2(
                database,
                "SELECT id, email, display_name, password_hash, role, active, must_change_password FROM users",
                -1,
                &statement,
                nullptr) != SQLITE_OK) {
            throw std::runtime_error(sqlite3_errmsg(database));
        }
        while (sqlite3_step(statement) == SQLITE_ROW) {
            User user;
            user.id = columnText(statement, 0);
            user.email = columnText(statement, 1);
            user.displayName = columnText(statement, 2);
            user.passwordHash = columnText(statement, 3);
            user.role = roleFromString(columnText(statement, 4));
            user.active = sqlite3_column_int(statement, 5) != 0;
            user.mustChangePassword = sqlite3_column_int(statement, 6) != 0;
            users_[user.id] = user;
        }
        sqlite3_finalize(statement);

        if (sqlite3_prepare_v2(database, "SELECT id, name, description FROM groups", -1, &statement, nullptr) != SQLITE_OK) {
            throw std::runtime_error(sqlite3_errmsg(database));
        }
        while (sqlite3_step(statement) == SQLITE_ROW) {
            Group group;
            group.id = columnText(statement, 0);
            group.name = columnText(statement, 1);
            group.description = columnText(statement, 2);
            groups_[group.id] = group;
        }
        sqlite3_finalize(statement);

        if (sqlite3_prepare_v2(database, "SELECT group_id, user_id FROM group_members", -1, &statement, nullptr) != SQLITE_OK) {
            throw std::runtime_error(sqlite3_errmsg(database));
        }
        while (sqlite3_step(statement) == SQLITE_ROW) {
            const auto groupId = columnText(statement, 0);
            const auto userId = columnText(statement, 1);
            if (groups_.contains(groupId)) {
                groups_[groupId].memberIds.push_back(userId);
            }
        }
        sqlite3_finalize(statement);

        if (sqlite3_prepare_v2(
                database,
                "SELECT id, name, description, status, image_url, opens_at, closes_at, results_visible_from, "
                "results_visible_until, vote_link_slug, results_link_slug FROM elections",
                -1,
                &statement,
                nullptr) != SQLITE_OK) {
            throw std::runtime_error(sqlite3_errmsg(database));
        }
        while (sqlite3_step(statement) == SQLITE_ROW) {
            Election election;
            election.id = columnText(statement, 0);
            election.name = columnText(statement, 1);
            election.description = columnText(statement, 2);
            election.status = statusFromString(columnText(statement, 3));
            election.imageUrl = columnText(statement, 4);
            election.opensAt = columnOptionalText(statement, 5);
            election.closesAt = columnOptionalText(statement, 6);
            election.resultsVisibleFrom = columnOptionalText(statement, 7);
            election.resultsVisibleUntil = columnOptionalText(statement, 8);
            election.voteLinkSlug = columnText(statement, 9);
            election.resultsLinkSlug = columnText(statement, 10);
            elections_[election.id] = election;
        }
        sqlite3_finalize(statement);

        auto appendRelation = [&](const char *sql, auto appender) {
            sqlite3_stmt *relationStatement = nullptr;
            if (sqlite3_prepare_v2(database, sql, -1, &relationStatement, nullptr) != SQLITE_OK) {
                throw std::runtime_error(sqlite3_errmsg(database));
            }
            while (sqlite3_step(relationStatement) == SQLITE_ROW) {
                appender(relationStatement);
            }
            sqlite3_finalize(relationStatement);
        };

        appendRelation("SELECT election_id, user_id FROM election_admins", [&](sqlite3_stmt *row) {
            const auto electionId = columnText(row, 0);
            if (elections_.contains(electionId)) {
                elections_[electionId].assignedAdminIds.push_back(columnText(row, 1));
            }
        });
        appendRelation("SELECT election_id, user_id FROM election_participant_users", [&](sqlite3_stmt *row) {
            const auto electionId = columnText(row, 0);
            if (elections_.contains(electionId)) {
                elections_[electionId].participantUserIds.push_back(columnText(row, 1));
            }
        });
        appendRelation("SELECT election_id, group_id FROM election_participant_groups", [&](sqlite3_stmt *row) {
            const auto electionId = columnText(row, 0);
            if (elections_.contains(electionId)) {
                elections_[electionId].participantGroupIds.push_back(columnText(row, 1));
            }
        });
        appendRelation("SELECT election_id, user_id FROM election_eligible_voters", [&](sqlite3_stmt *row) {
            const auto electionId = columnText(row, 0);
            if (elections_.contains(electionId)) {
                elections_[electionId].eligibleVoterIds.insert(columnText(row, 1));
            }
        });

        appendRelation(
            "SELECT id, election_id, name, description, image_url FROM election_categories ORDER BY rowid",
            [&](sqlite3_stmt *row) {
                const auto electionId = columnText(row, 1);
                if (!elections_.contains(electionId)) {
                    return;
                }
                ElectionCategory category;
                category.id = columnText(row, 0);
                category.name = columnText(row, 2);
                category.description = columnText(row, 3);
                category.imageUrl = columnText(row, 4);
                elections_[electionId].categories.push_back(category);
            });

        appendRelation("SELECT category_id, user_id FROM category_excluded_voters", [&](sqlite3_stmt *row) {
            const auto categoryId = columnText(row, 0);
            for (auto &[_, election] : elections_) {
                auto categoryFound = std::find_if(election.categories.begin(), election.categories.end(), [&](const ElectionCategory &category) {
                    return category.id == categoryId;
                });
                if (categoryFound == election.categories.end()) {
                    continue;
                }
                categoryFound->excludedVoterIds.push_back(columnText(row, 1));
                break;
            }
        });

        appendRelation(
            "SELECT id, category_id, name, description, image_url FROM nominees ORDER BY rowid",
            [&](sqlite3_stmt *row) {
                const auto categoryId = columnText(row, 1);
                for (auto &[_, election] : elections_) {
                    auto categoryFound = std::find_if(election.categories.begin(), election.categories.end(), [&](const ElectionCategory &category) {
                        return category.id == categoryId;
                    });
                    if (categoryFound == election.categories.end()) {
                        continue;
                    }
                    Nominee nominee;
                    nominee.id = columnText(row, 0);
                    nominee.name = columnText(row, 2);
                    nominee.description = columnText(row, 3);
                    nominee.imageUrl = columnText(row, 4);
                    categoryFound->nominees.push_back(nominee);
                    break;
                }
            });

        if (sqlite3_prepare_v2(database, "SELECT id, election_id, user_id, submitted_at FROM ballots", -1, &statement, nullptr) != SQLITE_OK) {
            throw std::runtime_error(sqlite3_errmsg(database));
        }
        while (sqlite3_step(statement) == SQLITE_ROW) {
            Ballot ballot;
            ballot.id = columnText(statement, 0);
            ballot.electionId = columnText(statement, 1);
            ballot.userId = columnText(statement, 2);
            ballot.submittedAt = columnText(statement, 3);
            ballots_[ballot.id] = ballot;
        }
        sqlite3_finalize(statement);

        appendRelation("SELECT ballot_id, category_id, nominee_id FROM ballot_choices", [&](sqlite3_stmt *row) {
            const auto ballotId = columnText(row, 0);
            if (ballots_.contains(ballotId)) {
                ballots_[ballotId].selections[columnText(row, 1)] = columnText(row, 2);
            }
        });
    } catch (...) {
        sqlite3_close(database);
        throw;
    }
    sqlite3_close(database);

    if (users_.empty()) {
        seed();
        saveStateUnlocked();
    }
}

void AppState::saveStateUnlocked() const {
    fs::create_directories("storage");
    sqlite3 *database = nullptr;
    if (sqlite3_open(dataFilePath().c_str(), &database) != SQLITE_OK) {
        const std::string message = database ? sqlite3_errmsg(database) : "Impossible d'ouvrir la base SQLite";
        if (database) {
            sqlite3_close(database);
        }
        throw std::runtime_error(message);
    }

    try {
        executeSql(database, "PRAGMA foreign_keys = ON;");
        executeSql(database, "BEGIN TRANSACTION;");
        executeSql(
            database,
            "DELETE FROM ballot_choices;"
            "DELETE FROM ballots;"
            "DELETE FROM nominees;"
            "DELETE FROM category_excluded_voters;"
            "DELETE FROM election_categories;"
            "DELETE FROM election_eligible_voters;"
            "DELETE FROM election_participant_groups;"
            "DELETE FROM election_participant_users;"
            "DELETE FROM election_admins;"
            "DELETE FROM elections;"
            "DELETE FROM group_members;"
            "DELETE FROM groups;"
            "DELETE FROM users;");

        auto insertWithStatement = [&](const char *sql, auto binder) {
            sqlite3_stmt *statement = nullptr;
            if (sqlite3_prepare_v2(database, sql, -1, &statement, nullptr) != SQLITE_OK) {
                throw std::runtime_error(sqlite3_errmsg(database));
            }
            try {
                binder(statement);
            } catch (...) {
                sqlite3_finalize(statement);
                throw;
            }
            sqlite3_finalize(statement);
        };

        insertWithStatement(
            "INSERT INTO users (id, email, display_name, password_hash, role, active, must_change_password) VALUES (?, ?, ?, ?, ?, ?, ?)",
            [&](sqlite3_stmt *statement) {
                for (const auto &[_, user] : users_) {
                    sqlite3_reset(statement);
                    sqlite3_clear_bindings(statement);
                    bindText(statement, 1, user.id);
                    bindText(statement, 2, user.email);
                    bindText(statement, 3, user.displayName);
                    bindText(statement, 4, user.passwordHash);
                    bindText(statement, 5, roleToString(user.role));
                    sqlite3_bind_int(statement, 6, user.active ? 1 : 0);
                    sqlite3_bind_int(statement, 7, user.mustChangePassword ? 1 : 0);
                    stepDone(statement);
                }
            });

        insertWithStatement(
            "INSERT INTO groups (id, name, description) VALUES (?, ?, ?)",
            [&](sqlite3_stmt *statement) {
                for (const auto &[_, group] : groups_) {
                    sqlite3_reset(statement);
                    sqlite3_clear_bindings(statement);
                    bindText(statement, 1, group.id);
                    bindText(statement, 2, group.name);
                    bindText(statement, 3, group.description);
                    stepDone(statement);
                }
            });

        insertWithStatement(
            "INSERT INTO group_members (group_id, user_id) VALUES (?, ?)",
            [&](sqlite3_stmt *statement) {
                for (const auto &[_, group] : groups_) {
                    for (const auto &userId : group.memberIds) {
                        sqlite3_reset(statement);
                        sqlite3_clear_bindings(statement);
                        bindText(statement, 1, group.id);
                        bindText(statement, 2, userId);
                        stepDone(statement);
                    }
                }
            });

        insertWithStatement(
            "INSERT INTO elections (id, name, description, status, image_url, opens_at, closes_at, results_visible_from, results_visible_until, vote_link_slug, results_link_slug) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
            [&](sqlite3_stmt *statement) {
                for (const auto &[_, election] : elections_) {
                    sqlite3_reset(statement);
                    sqlite3_clear_bindings(statement);
                    bindText(statement, 1, election.id);
                    bindText(statement, 2, election.name);
                    bindText(statement, 3, election.description);
                    bindText(statement, 4, statusToString(election.status));
                    bindText(statement, 5, election.imageUrl);
                    bindOptionalText(statement, 6, election.opensAt);
                    bindOptionalText(statement, 7, election.closesAt);
                    bindOptionalText(statement, 8, election.resultsVisibleFrom);
                    bindOptionalText(statement, 9, election.resultsVisibleUntil);
                    bindText(statement, 10, election.voteLinkSlug);
                    bindText(statement, 11, election.resultsLinkSlug);
                    stepDone(statement);
                }
            });

        insertWithStatement("INSERT INTO election_admins (election_id, user_id) VALUES (?, ?)", [&](sqlite3_stmt *statement) {
            for (const auto &[_, election] : elections_) {
                for (const auto &userId : election.assignedAdminIds) {
                    sqlite3_reset(statement);
                    sqlite3_clear_bindings(statement);
                    bindText(statement, 1, election.id);
                    bindText(statement, 2, userId);
                    stepDone(statement);
                }
            }
        });

        insertWithStatement("INSERT INTO election_participant_users (election_id, user_id) VALUES (?, ?)", [&](sqlite3_stmt *statement) {
            for (const auto &[_, election] : elections_) {
                for (const auto &userId : election.participantUserIds) {
                    sqlite3_reset(statement);
                    sqlite3_clear_bindings(statement);
                    bindText(statement, 1, election.id);
                    bindText(statement, 2, userId);
                    stepDone(statement);
                }
            }
        });

        insertWithStatement("INSERT INTO election_participant_groups (election_id, group_id) VALUES (?, ?)", [&](sqlite3_stmt *statement) {
            for (const auto &[_, election] : elections_) {
                for (const auto &groupId : election.participantGroupIds) {
                    sqlite3_reset(statement);
                    sqlite3_clear_bindings(statement);
                    bindText(statement, 1, election.id);
                    bindText(statement, 2, groupId);
                    stepDone(statement);
                }
            }
        });

        insertWithStatement("INSERT INTO election_eligible_voters (election_id, user_id) VALUES (?, ?)", [&](sqlite3_stmt *statement) {
            for (const auto &[_, election] : elections_) {
                for (const auto &userId : election.eligibleVoterIds) {
                    sqlite3_reset(statement);
                    sqlite3_clear_bindings(statement);
                    bindText(statement, 1, election.id);
                    bindText(statement, 2, userId);
                    stepDone(statement);
                }
            }
        });

        insertWithStatement(
            "INSERT INTO election_categories (id, election_id, name, description, image_url) VALUES (?, ?, ?, ?, ?)",
            [&](sqlite3_stmt *statement) {
                for (const auto &[_, election] : elections_) {
                    for (const auto &category : election.categories) {
                        sqlite3_reset(statement);
                        sqlite3_clear_bindings(statement);
                        bindText(statement, 1, category.id);
                        bindText(statement, 2, election.id);
                        bindText(statement, 3, category.name);
                        bindText(statement, 4, category.description);
                        bindText(statement, 5, category.imageUrl);
                        stepDone(statement);
                    }
                }
            });

        insertWithStatement(
            "INSERT INTO category_excluded_voters (category_id, user_id) VALUES (?, ?)",
            [&](sqlite3_stmt *statement) {
                for (const auto &[_, election] : elections_) {
                    for (const auto &category : election.categories) {
                        for (const auto &userId : category.excludedVoterIds) {
                            sqlite3_reset(statement);
                            sqlite3_clear_bindings(statement);
                            bindText(statement, 1, category.id);
                            bindText(statement, 2, userId);
                            stepDone(statement);
                        }
                    }
                }
            });

        insertWithStatement(
            "INSERT INTO nominees (id, category_id, name, description, image_url) VALUES (?, ?, ?, ?, ?)",
            [&](sqlite3_stmt *statement) {
                for (const auto &[_, election] : elections_) {
                    for (const auto &category : election.categories) {
                        for (const auto &nominee : category.nominees) {
                            sqlite3_reset(statement);
                            sqlite3_clear_bindings(statement);
                            bindText(statement, 1, nominee.id);
                            bindText(statement, 2, category.id);
                            bindText(statement, 3, nominee.name);
                            bindText(statement, 4, nominee.description);
                            bindText(statement, 5, nominee.imageUrl);
                            stepDone(statement);
                        }
                    }
                }
            });

        insertWithStatement(
            "INSERT INTO ballots (id, election_id, user_id, submitted_at) VALUES (?, ?, ?, ?)",
            [&](sqlite3_stmt *statement) {
                for (const auto &[_, ballot] : ballots_) {
                    sqlite3_reset(statement);
                    sqlite3_clear_bindings(statement);
                    bindText(statement, 1, ballot.id);
                    bindText(statement, 2, ballot.electionId);
                    bindText(statement, 3, ballot.userId);
                    bindText(statement, 4, ballot.submittedAt);
                    stepDone(statement);
                }
            });

        insertWithStatement(
            "INSERT INTO ballot_choices (ballot_id, category_id, nominee_id) VALUES (?, ?, ?)",
            [&](sqlite3_stmt *statement) {
                for (const auto &[_, ballot] : ballots_) {
                    for (const auto &[categoryId, nomineeId] : ballot.selections) {
                        sqlite3_reset(statement);
                        sqlite3_clear_bindings(statement);
                        bindText(statement, 1, ballot.id);
                        bindText(statement, 2, categoryId);
                        bindText(statement, 3, nomineeId);
                        stepDone(statement);
                    }
                }
            });

        executeSql(database, "COMMIT;");
    } catch (...) {
        sqlite3_exec(database, "ROLLBACK;", nullptr, nullptr, nullptr);
        sqlite3_close(database);
        throw;
    }
    sqlite3_close(database);
}

void AppState::seed() {
    User superAdmin{
        uuid(),
        "superadmin@endorium.dev",
        "Super Administrateur",
        hashPassword("ChangeMe123!"),
        Role::SuperAdmin,
        true,
        true};

    users_[superAdmin.id] = superAdmin;
}

}  // namespace endorium
