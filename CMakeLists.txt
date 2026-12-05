cmake_minimum_required(VERSION 3.22)

project(
  Assignment11
  VERSION 1.0
  DESCRIPTION "cmake for a11."
  LANGUAGES C)

add_executable(server src/server.c)
add_executable(client src/client.c)
