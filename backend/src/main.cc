#include <functional>
#include <filesystem>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include <drogon/HttpAppFramework.h>
#include <drogon/drogon.h>

#include "AppState.h"

using namespace drogon;
using namespace endorium;

namespace fs = std::filesystem;

namespace {

constexpr std::string_view kUploadRoot = "storage/uploads";

HttpResponsePtr jsonResponse(const Json::Value &payload, HttpStatusCode status = k200OK) {
    auto response = HttpResponse::newHttpJsonResponse(payload);
    response->setStatusCode(status);
    response->addHeader("Access-Control-Allow-Origin", "*");
    response->addHeader("Access-Control-Allow-Headers", "Authorization, Content-Type");
    response->addHeader("Access-Control-Allow-Methods", "GET, POST, PATCH, DELETE, OPTIONS");
    return response;
}

HttpResponsePtr errorResponse(const std::string &message, HttpStatusCode status = k400BadRequest) {
    Json::Value payload(Json::objectValue);
    payload["message"] = message;
    return jsonResponse(payload, status);
}

std::string bearerToken(const HttpRequestPtr &request) {
    const auto header = request->getHeader("Authorization");
    constexpr std::string_view prefix = "Bearer ";
    if (header.rfind(prefix.data(), 0) == 0) {
        return header.substr(prefix.size());
    }
    return {};
}

Json::Value parseJson(const HttpRequestPtr &request) {
    auto json = request->getJsonObject();
    if (!json) {
        throw std::runtime_error("Corps JSON invalide");
    }
    return *json;
}

std::optional<fs::path> resolveRelativePath(const fs::path &root, const std::string &relativePath) {
    fs::path requested(relativePath);
    if (requested.is_absolute()) {
        return std::nullopt;
    }

    const auto normalized = requested.lexically_normal();
    for (const auto &part : normalized) {
        if (part == "..") {
            return std::nullopt;
        }
    }

    return (root / normalized).lexically_normal();
}

HttpResponsePtr fileResponseIfExists(const fs::path &fullPath, const HttpRequestPtr &request) {
    std::error_code errorCode;
    if (!fs::is_regular_file(fullPath, errorCode)) {
        return {};
    }

    return HttpResponse::newFileResponse(fullPath.string(), "", CT_NONE, "", request);
}

std::string detectDocumentRoot() {
    const fs::path candidates[] = {
        fs::path("public"),
        fs::path("../frontend/dist"),
        fs::path("../public")
    };

    for (const auto &candidate : candidates) {
        std::error_code errorCode;
        if (fs::exists(candidate / "index.html", errorCode)) {
            return candidate.string();
        }
    }

    return "public";
}

User requireUser(const std::shared_ptr<AppState> &state, const HttpRequestPtr &request) {
    auto user = state->userFromAccessToken(bearerToken(request));
    if (!user.has_value()) {
        throw std::runtime_error("Authentification requise");
    }
    return user.value();
}

void requireAdmin(const User &user) {
    if (user.role != Role::SuperAdmin && user.role != Role::VoteAdmin) {
        throw std::runtime_error("Accès admin requis");
    }
}

}  // namespace

int main() {
    auto state = std::make_shared<AppState>();
    const auto documentRoot = detectDocumentRoot();
    app().setLogLevel(trantor::Logger::kInfo);
    app().addListener("0.0.0.0", 8080);
    app().setDocumentRoot(documentRoot);
    app().setUploadPath("storage/uploads");

    app().registerPostHandlingAdvice([](const HttpRequestPtr &, const HttpResponsePtr &response) {
        response->addHeader("Access-Control-Allow-Origin", "*");
        response->addHeader("Access-Control-Allow-Headers", "Authorization, Content-Type");
        response->addHeader("Access-Control-Allow-Methods", "GET, POST, PATCH, DELETE, OPTIONS");
    });

    app().registerHandler(
        "/api/auth/login",
        [state](const HttpRequestPtr &request, std::function<void(const HttpResponsePtr &)> &&callback) {
            try {
                const auto body = parseJson(request);
                auto user = state->authenticate(body.get("email", "").asString(), body.get("password", "").asString());
                if (!user.has_value()) {
                    callback(errorResponse("Identifiants invalides", k401Unauthorized));
                    return;
                }
                callback(jsonResponse(state->issueTokens(user.value())));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what()));
            }
        },
        {Post, Options});

    app().registerHandler(
        "/api/auth/refresh",
        [state](const HttpRequestPtr &request, std::function<void(const HttpResponsePtr &)> &&callback) {
            try {
                const auto body = parseJson(request);
                callback(jsonResponse(state->refreshTokens(body.get("refreshToken", "").asString())));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k401Unauthorized));
            }
        },
        {Post, Options});

    app().registerHandler(
        "/api/auth/logout",
        [state](const HttpRequestPtr &request, std::function<void(const HttpResponsePtr &)> &&callback) {
            try {
                const auto body = parseJson(request);
                state->logoutTokens(bearerToken(request), body.get("refreshToken", "").asString());
                callback(jsonResponse(Json::Value(Json::objectValue), k204NoContent));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what()));
            }
        },
        {Post, Options});

    app().registerHandler(
        "/api/auth/change-password",
        [state](const HttpRequestPtr &request, std::function<void(const HttpResponsePtr &)> &&callback) {
            try {
                auto user = requireUser(state, request);
                const auto body = parseJson(request);
                callback(jsonResponse(
                    state->changePassword(
                        user,
                        body.get("currentPassword", "").asString(),
                        body.get("newPassword", "").asString())));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k400BadRequest));
            }
        },
        {Post, Options});

    app().registerHandler(
        "/api/auth/me",
        [state](const HttpRequestPtr &request, std::function<void(const HttpResponsePtr &)> &&callback) {
            try {
                auto user = requireUser(state, request);
                Json::Value payload(Json::objectValue);
                payload["user"] = toJson(user);
                callback(jsonResponse(payload));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k401Unauthorized));
            }
        },
        {Get, Options});

    app().registerHandler(
        "/api/admin/users",
        [state](const HttpRequestPtr &request, std::function<void(const HttpResponsePtr &)> &&callback) {
            try {
                auto user = requireUser(state, request);
                requireAdmin(user);
                if (request->method() == Get) {
                    callback(jsonResponse(state->listUsersJson()));
                    return;
                }
                callback(jsonResponse(state->createUser(parseJson(request)), k201Created));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k403Forbidden));
            }
        },
        {Get, Post, Options});

    app().registerHandler(
        "/api/admin/users/import",
        [state](const HttpRequestPtr &request, std::function<void(const HttpResponsePtr &)> &&callback) {
            try {
                auto user = requireUser(state, request);
                requireAdmin(user);
                const auto body = parseJson(request);
                callback(jsonResponse(state->importUsersFromCsv(body.get("csv", "").asString())));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k403Forbidden));
            }
        },
        {Post, Options});

    app().registerHandler(
        "/api/admin/users/{1}",
        [state](const HttpRequestPtr &request, std::function<void(const HttpResponsePtr &)> &&callback, const std::string &userId) {
            try {
                auto user = requireUser(state, request);
                requireAdmin(user);
                callback(jsonResponse(state->updateUser(userId, parseJson(request))));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k403Forbidden));
            }
        },
        {Patch, Options});

    app().registerHandler(
        "/api/admin/groups",
        [state](const HttpRequestPtr &request, std::function<void(const HttpResponsePtr &)> &&callback) {
            try {
                auto user = requireUser(state, request);
                requireAdmin(user);
                if (request->method() == Get) {
                    callback(jsonResponse(state->listGroupsJson()));
                    return;
                }
                callback(jsonResponse(state->createGroup(parseJson(request)), k201Created));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k403Forbidden));
            }
        },
        {Get, Post, Options});

    app().registerHandler(
        "/api/admin/groups/{1}",
        [state](const HttpRequestPtr &request, std::function<void(const HttpResponsePtr &)> &&callback, const std::string &groupId) {
            try {
                auto user = requireUser(state, request);
                requireAdmin(user);
                callback(jsonResponse(state->updateGroup(groupId, parseJson(request))));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k403Forbidden));
            }
        },
        {Patch, Options});

    app().registerHandler(
        "/api/admin/groups/{1}/members",
        [state](const HttpRequestPtr &request, std::function<void(const HttpResponsePtr &)> &&callback, const std::string &groupId) {
            try {
                auto user = requireUser(state, request);
                requireAdmin(user);
                const auto body = parseJson(request);
                std::vector<std::string> userIds;
                for (const auto &entry : body["userIds"]) {
                    userIds.push_back(entry.asString());
                }
                callback(jsonResponse(state->addGroupMembers(groupId, userIds)));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k403Forbidden));
            }
        },
        {Post, Options});

    app().registerHandler(
        "/api/admin/groups/{1}/members/{2}",
        [state](const HttpRequestPtr &request,
                std::function<void(const HttpResponsePtr &)> &&callback,
                const std::string &groupId,
                const std::string &userId) {
            try {
                auto user = requireUser(state, request);
                requireAdmin(user);
                callback(jsonResponse(state->removeGroupMember(groupId, userId)));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k403Forbidden));
            }
        },
        {Delete, Options});

    app().registerHandler(
        "/api/admin/elections",
        [state](const HttpRequestPtr &request, std::function<void(const HttpResponsePtr &)> &&callback) {
            try {
                auto user = requireUser(state, request);
                requireAdmin(user);
                if (request->method() == Get) {
                    callback(jsonResponse(state->listElectionsJson(user)));
                    return;
                }
                callback(jsonResponse(state->upsertElection(parseJson(request)), k201Created));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k403Forbidden));
            }
        },
        {Get, Post, Options});

    app().registerHandler(
        "/api/admin/elections/{1}",
        [state](const HttpRequestPtr &request,
                std::function<void(const HttpResponsePtr &)> &&callback,
                const std::string &electionId) {
            try {
                auto user = requireUser(state, request);
                requireAdmin(user);
                if (request->method() == Get) {
                    callback(jsonResponse(state->getElectionDetailJson(electionId, user)));
                    return;
                }
                if (request->method() == Delete) {
                    const auto deleted = state->deleteElection(electionId, user);
                    callback(jsonResponse(Json::Value(Json::objectValue), deleted ? k204NoContent : k404NotFound));
                    return;
                }
                callback(jsonResponse(state->updateElection(electionId, parseJson(request), user)));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k403Forbidden));
            }
        },
        {Get, Patch, Delete, Options});

    app().registerHandler(
        "/api/admin/elections/{1}/{2}",
        [state](const HttpRequestPtr &request,
                std::function<void(const HttpResponsePtr &)> &&callback,
                const std::string &electionId,
                const std::string &action) {
            try {
                auto user = requireUser(state, request);
                requireAdmin(user);
                ElectionStatus status = ElectionStatus::Draft;
                if (action == "open") {
                    status = ElectionStatus::Open;
                } else if (action == "close") {
                    status = ElectionStatus::Closed;
                } else if (action == "archive") {
                    status = ElectionStatus::Archived;
                } else {
                    callback(errorResponse("Transition inconnue", k404NotFound));
                    return;
                }
                callback(jsonResponse(state->transitionElection(electionId, status, user)));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k403Forbidden));
            }
        },
        {Post, Options});

    app().registerHandler(
        "/api/admin/uploads",
        [state](const HttpRequestPtr &request, std::function<void(const HttpResponsePtr &)> &&callback) {
            try {
                auto user = requireUser(state, request);
                requireAdmin(user);
                const auto body = parseJson(request);
                callback(jsonResponse(
                    state->uploadAsset(body.get("fileName", "asset.bin").asString(),
                                       body.get("contentBase64", "").asString()),
                    k201Created));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k403Forbidden));
            }
        },
        {Post, Options});

    app().registerHandler(
        "/uploads/{1:path}",
        [](const HttpRequestPtr &request,
           std::function<void(const HttpResponsePtr &)> &&callback,
           const std::string &relativePath) {
            const auto resolvedPath = resolveRelativePath(fs::path(kUploadRoot), relativePath);
            if (!resolvedPath.has_value()) {
                callback(errorResponse("Fichier introuvable", k404NotFound));
                return;
            }

            if (const auto response = fileResponseIfExists(*resolvedPath, request)) {
                callback(response);
                return;
            }

            callback(errorResponse("Fichier introuvable", k404NotFound));
        },
        {Get, Options});

    app().registerHandler(
        "/api/my/elections",
        [state](const HttpRequestPtr &request, std::function<void(const HttpResponsePtr &)> &&callback) {
            try {
                auto user = requireUser(state, request);
                callback(jsonResponse(state->listMyElectionsJson(user)));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k401Unauthorized));
            }
        },
        {Get, Options});

    app().registerHandler(
        "/api/vote/{1}",
        [state](const HttpRequestPtr &request, std::function<void(const HttpResponsePtr &)> &&callback, const std::string &slug) {
            try {
                auto user = requireUser(state, request);
                callback(jsonResponse(state->getVoteJson(slug, user)));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k403Forbidden));
            }
        },
        {Get, Options});

    app().registerHandler(
        "/api/vote/{1}/submit",
        [state](const HttpRequestPtr &request, std::function<void(const HttpResponsePtr &)> &&callback, const std::string &slug) {
            try {
                auto user = requireUser(state, request);
                callback(jsonResponse(state->submitVote(slug, user, parseJson(request))));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k403Forbidden));
            }
        },
        {Post, Options});

    app().registerHandler(
        "/api/results/{1}",
        [state](const HttpRequestPtr &, std::function<void(const HttpResponsePtr &)> &&callback, const std::string &slug) {
            try {
                callback(jsonResponse(state->getResultsJson(slug)));
            } catch (const std::exception &exception) {
                callback(errorResponse(exception.what(), k404NotFound));
            }
        },
        {Get, Options});

    app().registerHandler(
        "/{1:path}",
        [documentRoot](const HttpRequestPtr &request,
           std::function<void(const HttpResponsePtr &)> &&callback,
           const std::string &relativePath) {
            if (request->method() == Options) {
                callback(jsonResponse(Json::Value(Json::objectValue)));
                return;
            }

            const auto requestPath = request->path();
            if (requestPath == "/api" || requestPath.rfind("/api/", 0) == 0) {
                callback(errorResponse("Route introuvable", k404NotFound));
                return;
            }

            const auto publicPath = resolveRelativePath(fs::path(documentRoot), relativePath);
            if (publicPath.has_value()) {
                if (const auto response = fileResponseIfExists(*publicPath, request)) {
                    callback(response);
                    return;
                }
            }

            const auto indexPath = fs::path(documentRoot) / "index.html";
            if (const auto response = fileResponseIfExists(indexPath, request)) {
                callback(response);
                return;
            }

            callback(errorResponse("Route introuvable", k404NotFound));
        },
        {Get, Options});

    app().run();
}
