cmake_minimum_required(VERSION 3.20)
project(endorium_vote_backend LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Drogon CONFIG REQUIRED)
find_package(OpenSSL REQUIRED)

add_executable(endorium-vote-backend
  src/main.cc
  src/AppState.cc
)

target_include_directories(endorium-vote-backend PRIVATE src)
target_link_libraries(endorium-vote-backend PRIVATE Drogon::Drogon OpenSSL::SSL OpenSSL::Crypto sqlite3)
