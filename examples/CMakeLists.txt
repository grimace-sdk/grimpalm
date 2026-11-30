cmake_minimum_required(VERSION 3.20)
project(grimpalm_examples C)
include(Grimpalm)

grimpalm_add_executable(fullscreen fullscreen/main.c NAME "Fullscreen" CREATOR GPfs VERSION 0.1)
