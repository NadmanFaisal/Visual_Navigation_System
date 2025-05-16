#define CATCH_CONFIG_MAIN 

#include "catch.hpp"
#include "template-opencv.hpp"

TEST_CASE("Test Steering Clamp 1.")
{
    SteeringAlgorithm sa;
    REQUIRE(sa.clampSteering(35));
}