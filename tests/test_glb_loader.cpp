#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include "GlbLoader.h"
#include <cstring>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace
{
using Json = nlohmann::json;
struct Fixture
{
    Json json;
    std::vector<unsigned char> bin;
    Fixture()
    {
        const float values[] = {0,0,0, 1,0,0, 0,1,0,
                               0,0,1, 0,0,1, 0,0,1,
                               0,0, 1,0, 0,1};
        bin.resize(sizeof(values));
        std::memcpy(bin.data(), values, sizeof(values));
        json = {
            {"asset", {{"version", "2.0"}}}, {"scene", 0},
            {"scenes", {{{"nodes", {0}}}}}, {"nodes", {{{"mesh", 0}}}},
            {"meshes", {{{"primitives", {{{"mode", 4}, {"attributes", {
                {"POSITION", 0}, {"NORMAL", 1}, {"TEXCOORD_0", 2}}}}}}}}},
            {"buffers", {{{"byteLength", bin.size()}}}},
            {"bufferViews", {{{"buffer", 0}, {"byteOffset", 0}, {"byteLength", 36}},
                             {{"buffer", 0}, {"byteOffset", 36}, {"byteLength", 36}},
                             {{"buffer", 0}, {"byteOffset", 72}, {"byteLength", 24}}}},
            {"accessors", {{{"bufferView", 0}, {"componentType", 5126}, {"count", 3}, {"type", "VEC3"}},
                           {{"bufferView", 1}, {"componentType", 5126}, {"count", 3}, {"type", "VEC3"}},
                           {{"bufferView", 2}, {"componentType", 5126}, {"count", 3}, {"type", "VEC2"}}}}
        };
    }
    void Indices(int componentType)
    {
        const unsigned width = componentType == 5121 ? 1 : componentType == 5123 ? 2 : 4;
        json["bufferViews"].push_back({{"buffer", 0}, {"byteOffset", bin.size()}, {"byteLength", 3 * width}});
        for (unsigned index : {2u, 0u, 1u})
            for (unsigned byte = 0; byte < width; ++byte)
                bin.push_back(static_cast<unsigned char>(index >> (8 * byte)));
        json["buffers"][0]["byteLength"] = bin.size();
        json["accessors"].push_back({{"bufferView", 3}, {"componentType", componentType}, {"count", 3}, {"type", "SCALAR"}});
        json["meshes"][0]["primitives"][0]["indices"] = 3;
    }
    std::vector<unsigned char> Bytes() const
    {
        std::string text = json.dump();
        while (text.size() % 4) text += ' ';
        auto binary = bin;
        while (binary.size() % 4) binary.push_back(0);
        std::vector<unsigned char> bytes;
        auto word = [&](unsigned value) {
            for (unsigned i = 0; i < 4; ++i) bytes.push_back(static_cast<unsigned char>(value >> (8*i)));
        };
        word(0x46546c67); word(2); word(28 + text.size() + binary.size());
        word(text.size()); word(0x4e4f534a);
        bytes.insert(bytes.end(), text.begin(), text.end());
        word(binary.size()); word(0x004e4942);
        bytes.insert(bytes.end(), binary.begin(), binary.end());
        return bytes;
    }
    Geometry Load() const
    {
        const auto bytes = Bytes();
        return GlbLoader::LoadMemory(bytes.data(), bytes.size(), "fixture.glb");
    }
};
void Reject(const Fixture& fixture)
{
    try { fixture.Load(); FAIL() << "accepted invalid fixture"; }
    catch (const std::runtime_error& error)
    { EXPECT_NE(std::string(error.what()).find("fixture.glb"), std::string::npos); }
}
}

TEST(GlbLoader, LoadsAllExportedAssets)
{
    const char* names[] = {"player-body", "player-turret", "item", "enemy-body", "enemy-barrel", "enemy-turret"};
    const unsigned counts[] = {912, 444, 240, 36, 36, 24};
    for (unsigned i = 0; i < 6; ++i)
    {
        SCOPED_TRACE(names[i]);
        const auto geometry = GlbLoader::Load(std::string("models/") + names[i] + ".glb");
        EXPECT_EQ(geometry.vertices.size(), counts[i]);
        EXPECT_EQ(geometry.topology, PrimitiveTopology::TRIANGLES);
        EXPECT_TRUE(geometry.hasNormals);
        EXPECT_TRUE(geometry.hasTextureCoordinates);
        EXPECT_FALSE(geometry.hasColors);
    }
}
TEST(GlbLoader, PreservesAttributesAndUnsignedIndexOrder)
{
    const auto direct = Fixture().Load();
    EXPECT_FLOAT_EQ(direct.vertices[1].x, 1);
    EXPECT_FLOAT_EQ(direct.vertices[1].u, 1);
    EXPECT_FLOAT_EQ(direct.vertices[2].normalZ, 1);
    for (int type : {5121, 5123, 5125})
    {
        Fixture f; f.Indices(type);
        const auto indexed = f.Load();
        EXPECT_EQ(indexed.vertices.size(), 3u);
        EXPECT_FLOAT_EQ(indexed.vertices[0].y, 1);
        EXPECT_FLOAT_EQ(indexed.vertices[0].v, 1);
        EXPECT_FLOAT_EQ(indexed.vertices[2].x, 1);
    }
}
TEST(GlbLoader, AcceptsInterleavedAttributes)
{
    Fixture f;
    const float vertices[] = {0,0,0,0,0,1,0,0, 1,0,0,0,0,1,1,0, 0,1,0,0,0,1,0,1};
    std::memcpy(f.bin.data(), vertices, sizeof(vertices));
    f.json["bufferViews"] = {{{"buffer",0},{"byteLength",96},{"byteStride",32}}};
    for (unsigned i = 0; i < 3; ++i)
    {
        f.json["accessors"][i]["bufferView"] = 0;
        f.json["accessors"][i]["byteOffset"] = i * 12;
    }
    const auto geometry = f.Load();
    EXPECT_FLOAT_EQ(geometry.vertices[2].y, 1);
    EXPECT_FLOAT_EQ(geometry.vertices[2].v, 1);
}
TEST(GlbLoader, RejectsTruncatedAndIncorrectFraming)
{
    auto bytes = Fixture().Bytes();
    for (std::size_t length = 0; length < bytes.size(); ++length)
        EXPECT_THROW(GlbLoader::LoadMemory(bytes.data(), length, "short.glb"), std::runtime_error);
    bytes[0] = 0;
    EXPECT_THROW(GlbLoader::LoadMemory(bytes.data(), bytes.size(), "magic.glb"), std::runtime_error);
    EXPECT_THROW(GlbLoader::Load("models/does-not-exist.glb"), std::runtime_error);
}
TEST(GlbLoader, RejectsOutOfBoundsAndMisalignedAccessors)
{
    for (auto mutation : {Json{{"count",0}}, Json{{"count",2147483647}}, Json{{"byteOffset",1000}},
                          Json{{"byteOffset",1}}, Json{{"componentType",5123}}, Json{{"normalized",true}}})
    {
        Fixture f; f.json["accessors"][0].update(mutation); Reject(f);
    }
    Fixture f; f.json["bufferViews"][0]["byteLength"] = 100000; Reject(f);
    f = Fixture(); f.json["bufferViews"][0]["byteStride"] = 4; Reject(f);
    f = Fixture(); f.json["bufferViews"][0]["buffer"] = 99; Reject(f);
    f = Fixture(); f.json["accessors"][0]["bufferView"] = 99; Reject(f);
    f = Fixture(); f.json["accessors"][1]["count"] = 2; Reject(f);
    f = Fixture(); f.Indices(5123); f.bin[96] = 3; Reject(f);
}
TEST(GlbLoader, RejectsUnsupportedSceneAndMeshFeatures)
{
    Fixture f; f.json["nodes"][0]["translation"] = {0,0,0}; Reject(f);
    f = Fixture(); f.json["nodes"].push_back({{"mesh",0}}); Reject(f);
    f = Fixture(); f.json["meshes"].push_back(f.json["meshes"][0]); Reject(f);
    f = Fixture(); f.json["meshes"][0]["primitives"][0]["mode"] = 5; Reject(f);
    f = Fixture(); f.json["meshes"][0]["primitives"][0]["attributes"].erase("NORMAL"); Reject(f);
    f = Fixture(); f.json["buffers"][0]["uri"] = "external.bin"; Reject(f);
    f = Fixture(); f.json["extensionsRequired"] = {"KHR_draco_mesh_compression"}; Reject(f);
    f = Fixture(); f.json["materials"] = Json::array({Json::object()}); Reject(f);
    f = Fixture(); f.json["skins"] = {{{"joints", {0}}}}; Reject(f);
    f = Fixture(); f.json["accessors"][0]["sparse"] = {
        {"count",1}, {"indices",{{"bufferView",0},{"componentType",5121}}}, {"values",{{"bufferView",0}}}}; Reject(f);
}
TEST(GlbLoader, RejectsNonFiniteAttributesAndInvalidNormals)
{
    for (unsigned offset : {0,36,72})
    {
        Fixture f;
        const float value = std::numeric_limits<float>::quiet_NaN();
        std::memcpy(f.bin.data() + offset, &value, sizeof(value)); Reject(f);
    }
    Fixture f; std::memset(f.bin.data() + 36, 0, 12); Reject(f);
}

TEST(GlbLoader, EnemyAssetsMatchProductionGeometryWithDocumentedWinding)
{
    const Geometry sources[] = {SimpleGeometry::CreateEnemyBody(), SimpleGeometry::CreateEnemyBarrel(),
                                SimpleGeometry::CreateEnemyTurret()};
    const char* names[] = {"enemy-body", "enemy-barrel", "enemy-turret"};
    for (unsigned part = 0; part < 3; ++part)
    {
        const auto loaded = GlbLoader::Load(std::string("models/") + names[part] + ".glb");
        ASSERT_EQ(loaded.vertices.size(), sources[part].vertices.size());
        for (std::size_t i = 0; i < loaded.vertices.size(); ++i)
        {
            const unsigned order[] = {0, 2, 1};
            const auto& expected = sources[part].vertices[(i / 3) * 3 + order[i % 3]];
            const auto& actual = loaded.vertices[i];
            EXPECT_FLOAT_EQ(actual.x, expected.x);
            EXPECT_FLOAT_EQ(actual.y, expected.y);
            EXPECT_FLOAT_EQ(actual.z, expected.z);
            EXPECT_FLOAT_EQ(actual.u, expected.u);
            EXPECT_FLOAT_EQ(actual.v, expected.v);
            const double length = std::sqrt(double(expected.normalX)*expected.normalX +
                double(expected.normalY)*expected.normalY + double(expected.normalZ)*expected.normalZ);
            EXPECT_NEAR(actual.normalX, expected.normalX / length, 1e-6);
            EXPECT_NEAR(actual.normalY, expected.normalY / length, 1e-6);
            EXPECT_NEAR(actual.normalZ, expected.normalZ / length, 1e-6);
        }
    }
}
