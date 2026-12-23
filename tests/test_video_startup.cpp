#include <gtest/gtest.h>

#include <cstdlib>
#include <cstring>
#include <stdexcept>

#include "rendering/ModernRenderer.h"
#include "rendering/GpuGeometry.h"
#include "rendering/Matrix4.h"

#include "App.h"
#include "rendering/GLFunctions.h"
#include "rendering/GpuTexture.h"
#include "rendering/PlayerTankRendererImpl.h"
#include "rendering/EnemyTankRendererImpl.h"
#include "rendering/HUDData.h"

// Opt in on a machine with a display and OpenGL:
// TANKGAME_TEST_GL=1 ./tankgame_tests --gtest_filter=VideoStartupTest.*
// Old TANKGAME_RENDERER overrides also use the modern backend.
class VideoStartupTest : public ::testing::Test
{
protected:
    App app;
    SoundTask sound;
    VideoTask video;
    bool started = false;

    void SetUp() override
    {
        const char* enabled = std::getenv("TANKGAME_TEST_GL");
        if (!enabled || std::strcmp(enabled, "1") != 0)
            GTEST_SKIP() << "Set TANKGAME_TEST_GL=1 to test a real graphics context";

        app.soundTask = &sound;
        started = video.Start();
        ASSERT_TRUE(started);
    }

    void TearDown() override
    {
        if (started) video.Stop();
    }
};

TEST_F(VideoStartupTest, LoadsTextureFunctionsBeforeUpload)
{
    // Check before the upload so a missing loader fails without a null call.
    ASSERT_TRUE(GLFunctions::IsInitialized());
    const ImageData image{2, 2, PixelFormat::RGBA8,
                          std::vector<std::uint8_t>(2 * 2 * 4, 255)};
    const GpuTexture texture(image);
    texture.Bind();

    GLint minFilter = 0;
    glGetTexParameteriv(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, &minFilter);
    EXPECT_EQ(minFilter, GL_LINEAR_MIPMAP_LINEAR);
    EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST_F(VideoStartupTest, RefreshesDrawablePixelsAfterWindowResize)
{
    SDL_Window* window = SDL_GL_GetCurrentWindow();
    ASSERT_NE(window, nullptr);
    EXPECT_NE(SDL_GetWindowFlags(window) & SDL_WINDOW_ALLOW_HIGHDPI, 0u);
    EXPECT_NE(SDL_GetWindowFlags(window) & SDL_WINDOW_RESIZABLE, 0u);
    // Settings may select fullscreen; use a window for deterministic size changes.
    ASSERT_EQ(SDL_SetWindowFullscreen(window, 0), 0);
    for (const auto& size : {std::make_pair(801, 601), std::make_pair(997, 503)})
    {
        SDL_SetWindowSize(window, size.first, size.second);
        SDL_PumpEvents();
        int width = 0, height = 0;
        SDL_GL_GetDrawableSize(window, &width, &height);
        ASSERT_TRUE(video.RefreshDrawableSize());
        EXPECT_EQ(VideoTask::scrWidth, width);
        EXPECT_EQ(VideoTask::scrHeight, height);
    }
    EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST_F(VideoStartupTest, AppliesWindowedSettingsAtRuntime)
{
    const GameSettings original = VideoTask::currentSettings;
    GameSettings changed = original;
    changed.fullscreen = false;
    changed.width = 1024;
    changed.height = 768;
    changed.difficulty = 2;
    changed.soundEnabled = false;
    std::string error;
    ASSERT_TRUE(video.ApplySettings(changed, error)) << error;

    int width = 0, height = 0;
    SDL_GetWindowSize(SDL_GL_GetCurrentWindow(), &width, &height);
    EXPECT_EQ(width, 1024);
    EXPECT_EQ(height, 768);
    EXPECT_EQ(VideoTask::difficultySetting, 2);
    EXPECT_TRUE(sound.disable);

    GameSettings restore = original;
    restore.fullscreen = false;
    ASSERT_TRUE(video.ApplySettings(restore, error)) << error;
}

// Exercise the actual submission boundary, including quad triangulation and
// line topology, independently of the selected game renderer.

TEST_F(VideoStartupTest, CountsSubmittedDrawsAndTriangles)
{
    ModernRenderer renderer;
    const Matrix4 identity;
    const BasicMaterial material;
    const GpuGeometry quad(SimpleGeometry::CreateHorizontalSquare());
    const GpuGeometry loop(SimpleGeometry::CreateHorizontalSquare(.5f, PrimitiveTopology::LINE_LOOP));
    Geometry segment;
    segment.topology = PrimitiveTopology::LINES;
    segment.vertices.resize(2);
    const GpuGeometry line(segment);
    EXPECT_EQ(renderer.GetSubmissionStats().drawCalls, 0u);
    EXPECT_THROW(renderer.Draw(quad, nullptr, material, identity.Data(), false), std::invalid_argument);
    EXPECT_EQ(renderer.GetSubmissionStats().drawCalls, 0u);
    renderer.Draw(quad, identity.Data(), material, identity.Data(), false);
    renderer.Draw(quad, identity.Data(), material, identity.Data(), false);
    renderer.Draw(loop, identity.Data(), material, identity.Data(), false);
    renderer.Draw(line, identity.Data(), material, identity.Data(), false);
    EXPECT_EQ(renderer.GetSubmissionStats().drawCalls, 4u);
    EXPECT_EQ(renderer.GetSubmissionStats().triangles, 4u);
    EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
    ModernRenderer recreated;
    EXPECT_EQ(recreated.GetSubmissionStats().drawCalls, 0u);
    EXPECT_EQ(recreated.GetSubmissionStats().triangles, 0u);
}

#ifndef __EMSCRIPTEN__
// Exercise the macOS context contract on any desktop driver that supports it.
class CoreRendererTest : public ::testing::Test
{
protected:
    SDL_Window* window = nullptr;
    SDL_GLContext context = nullptr;
    bool videoInitialized = false;

    void SetUp() override
    {
        const char* enabled = std::getenv("TANKGAME_TEST_GL");
        if (!enabled || std::strcmp(enabled, "1") != 0)
            GTEST_SKIP() << "Set TANKGAME_TEST_GL=1 to test a real graphics context";
        ASSERT_EQ(SDL_InitSubSystem(SDL_INIT_VIDEO), 0) << SDL_GetError();
        videoInitialized = true;
        SDL_GL_ResetAttributes();
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        window = SDL_CreateWindow("Core renderer test", 0, 0, 64, 64,
                                  SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
        ASSERT_NE(window, nullptr) << SDL_GetError();
        context = SDL_GL_CreateContext(window);
        ASSERT_NE(context, nullptr) << SDL_GetError();
        std::string error;
        ASSERT_TRUE(GLFunctions::Initialize(error)) << error;
        ASSERT_TRUE(GLFunctions::IsCoreProfile());
    }

    void TearDown() override
    {
        if (context) {
            GLFunctions::Shutdown();
            SDL_GL_DeleteContext(context);
        }
        if (window) SDL_DestroyWindow(window);
        if (videoInitialized) {
            SDL_GL_ResetAttributes();
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }
};

TEST_F(CoreRendererTest, DrawsVisiblePixelsAfterVertexArrayBindingChanges)
{
    const Matrix4 identity;
    BasicMaterial material;
    material.green = material.blue = 0.0f;
    Geometry triangle;
    triangle.topology = PrimitiveTopology::TRIANGLES;
    triangle.vertices = {{-1, -1, 0}, {1, -1, 0}, {0, 1, 0}};
    const GpuGeometry geometry(triangle);
    glViewport(0, 0, 64, 64);
    glClearColor(0, 0, 0, 1);
    // Also cover destruction/recreation while the same context remains alive.
    for (int iteration = 0; iteration < 2; ++iteration) {
        ModernRenderer renderer;
        for (int draw = 0; draw < 2; ++draw) {
            GLFunctions::BindVertexArray(0);
            glClear(GL_COLOR_BUFFER_BIT);
            renderer.Draw(geometry, identity.Data(), material, identity.Data(), false);
            unsigned char pixel[4] = {};
            glReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
            EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
            EXPECT_GT(pixel[0], 240);
            EXPECT_LT(pixel[1], 10);
            EXPECT_LT(pixel[2], 10);
        }
    }
    EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
}
TEST_F(CoreRendererTest, ModernSharedRenderStateAvoidsFixedFunctionCalls)
{
    BaseRenderer base;
    PlayerTankRendererImpl player;
    ViewportManager viewports;
    CameraManager cameras;
    ResourceManager resources;
    RenderingPipeline pipeline(viewports, cameras, resources);
    ASSERT_TRUE(base.Initialize());
    ASSERT_TRUE(player.Initialize());
    ASSERT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
    for (IRenderer* renderer : {static_cast<IRenderer*>(&base),
                               static_cast<IRenderer*>(&player),
                               static_cast<IRenderer*>(&pipeline)}) {
        // DEBUG CheckGLError consumes errors into the logger; cover that path too.
        testing::internal::CaptureStdout();
        renderer->SetupRenderState();
        const GLenum setupError = glGetError();
        renderer->CleanupRenderState();
        const GLenum cleanupError = glGetError();
        const auto output = testing::internal::GetCapturedStdout();
        EXPECT_EQ(setupError, static_cast<GLenum>(GL_NO_ERROR));
        EXPECT_EQ(cleanupError, static_cast<GLenum>(GL_NO_ERROR));
        EXPECT_EQ(output.find("OpenGL Error"), std::string::npos) << output;
        EXPECT_TRUE(glIsEnabled(GL_DEPTH_TEST));
        EXPECT_TRUE(glIsEnabled(GL_CULL_FACE));
    }
    player.Cleanup();
    base.Cleanup();
}

TEST_F(CoreRendererTest, GeometryAssetAliasesShareReplacementAndSurviveOwnerReset)
{
    Geometry triangle;
    triangle.topology = PrimitiveTopology::TRIANGLES;
    triangle.vertices = {{-1, -1, 0}, {1, -1, 0}, {0, 1, 0}};
    GeometryAsset asset;
    GeometryAsset alias = asset;
    asset.SetGeometry(triangle);
    EXPECT_EQ(&asset.GetGpuGeometry(), &alias.GetGpuGeometry());
    EXPECT_EQ(alias.GetGpuGeometry().VertexCount(), 3u);
    triangle.vertices = {{-1, -1, 0}, {1, -1, 0}, {0, 1, 0},
                         {-1, -1, 0}, {1, -1, 0}, {0, 1, 0}};
    alias.SetGeometry(triangle);
    EXPECT_EQ(&asset.GetGpuGeometry(), &alias.GetGpuGeometry());
    EXPECT_EQ(asset.GetGpuGeometry().VertexCount(), 6u);
    Geometry invalid = triangle;
    invalid.vertices.pop_back();
    EXPECT_THROW(asset.SetGeometry(invalid), std::invalid_argument);
    EXPECT_EQ(alias.GetGpuGeometry().VertexCount(), 6u);

    asset = GeometryAsset{};
    EXPECT_THROW(asset.GetGpuGeometry(), std::logic_error);
    // The remaining owner must still submit valid pixels after catalogue reset.
    ModernRenderer renderer;
    Matrix4 identity;
    BasicMaterial material;
    material.green = material.blue = 0;
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glViewport(0, 0, 64, 64);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    renderer.Draw(alias.GetGpuGeometry(), identity.Data(), material, identity.Data(), false);
    unsigned char pixel[4] = {};
    glReadPixels(32, 32, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    EXPECT_GT(pixel[0], 240);
    EXPECT_LT(pixel[1], 10);
    EXPECT_LT(pixel[2], 10);
    alias = GeometryAsset{};
    EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST_F(CoreRendererTest, ModernGraphicsStartupFramesAndRecreationAvoidFixedFunctionCalls)
{
    App app{};
    TankHandler tanks;
    LevelHandler levels;
    GameTask game;
    // Borrow the fixture's core window; the fixture retains context ownership.
    struct CoreVideo : VideoTask {
        void Attach(SDL_Window* value) { window = value; }
    } video;
    video.Attach(window);
    app.videoTask = &video;
    app.gameTask = &game;
    GraphicsTask graphics;
    app.graphicsTask = &graphics;
    for (int iteration = 0; iteration < 2; ++iteration) {
        testing::internal::CaptureStdout();
        const bool started = graphics.Start();
        const GLenum startupError = glGetError();
        if (started) {
            EXPECT_TRUE(game.Start()); // Attach the world and load the title scene.
            graphics.Update();
            EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
            SceneData scene;
            scene.terrain.sizeX = scene.terrain.sizeZ = 4;
            scene.terrain.heightMap[1][1] = -1; // Exercise water ribbons.
            scene.terrain.heightMap[2][2] = 1;
            scene.terrain.drawWalls = scene.terrain.drawTop = true;
            scene.tanks.resize(2);
            scene.tanks[0].isPlayer = true;
            scene.tanks[0].playerId = -1;
            scene.tanks[1].position = Vector3(2, 0, 2);
            scene.bullets.emplace_back();
            scene.items.emplace_back();
            scene.effects.emplace_back();
            scene.effects.back().type = FxType::TYPE_SMOKE;
            scene.debugMode = true;
            scene.debugLines.push_back({Vector3(0, 1, 0), Vector3(3, 1, 3), Vector3(1, 0, 0)});
            scene.cameras.resize(2);
            for (auto& camera : scene.cameras) {
                camera.position = Vector3(5, 8, 10);
                camera.focus = Vector3(1, 0, 1);
            }
            auto ui = std::make_shared<UIRenderData>();
            ui->gameStarted = true;
            ui->playerHUDs.resize(2);
            ui->playerHUDs[1].playerId = 1;
            ui->menu.isVisible = true;
            ui->menu.numOptions = 1;
            ui->menu.menuOptions = {"Resume"};
            ui->menu.optionEnabled = {true};
            ui->debug.showDebugInfo = true;
            scene.uiData = ui;
            for (int players : {1, 2, 1}) {
                scene.numPlayers = ui->numPlayers = players;
                graphics.renderingPipeline->ConfigureViewports(players, 64, 64);
                graphics.renderingPipeline->RenderAllPlayerViews(scene);
                const auto& stats = graphics.renderingPipeline->GetRenderStats();
                EXPECT_EQ(stats.tanksRendered, 2);
                EXPECT_EQ(stats.effectsRendered, 1);
                EXPECT_EQ(stats.itemsRendered, 1);
                EXPECT_EQ(stats.bulletsRendered, 1);
                EXPECT_GT(stats.submissions.drawCalls, 0u);
                EXPECT_GT(stats.submissions.triangles, 0u);
                EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
            }
            scene.Clear();
            graphics.renderingPipeline->RenderAllPlayerViews(scene);
            EXPECT_EQ(graphics.renderingPipeline->GetRenderStats().effectsRendered, 0);
            EXPECT_EQ(graphics.renderingPipeline->GetRenderStats().tanksRendered, 0);
            game.Stop();
        }
        graphics.Stop();
        const GLenum shutdownError = glGetError();
        const auto output = testing::internal::GetCapturedStdout();
        if (HasFailure()) ADD_FAILURE() << output;
        EXPECT_TRUE(started) << output;
        EXPECT_EQ(startupError, static_cast<GLenum>(GL_NO_ERROR));
        EXPECT_EQ(shutdownError, static_cast<GLenum>(GL_NO_ERROR));
        EXPECT_EQ(output.find("OpenGL Error"), std::string::npos) << output;
        EXPECT_EQ(graphics.resourceManager, nullptr);
        EXPECT_EQ(graphics.renderingPipeline, nullptr);
    }
}

#endif

TEST_F(VideoStartupTest, GlbModelCatalogueUploadsAndReinitializes)
{
    ResourceManager resources;
    const GeometryResource models[] = {GeometryResource::TankBody,
        GeometryResource::TankTurret, GeometryResource::Item, GeometryResource::EnemyBody,
        GeometryResource::EnemyBarrel, GeometryResource::EnemyTurret};
    const std::size_t counts[] = {912, 444, 240, 36, 36, 24};
    for (int cycle = 0; cycle < 2; ++cycle)
    {
        ASSERT_TRUE(resources.Initialize());
        EXPECT_TRUE(resources.AreMeshesLoaded());
        EXPECT_TRUE(resources.IsGeometryReady());
        for (unsigned i = 0; i < 6; ++i)
        {
            const auto& geometry = resources.GetGeometry(models[i]).GetGpuGeometry();
            EXPECT_EQ(geometry.VertexCount(), counts[i]);
            EXPECT_EQ(geometry.DrawMode(), GeometryDrawMode::TRIANGLES);
            EXPECT_TRUE(geometry.Layout().hasNormals);
            EXPECT_TRUE(geometry.Layout().hasTextureCoordinates);
            EXPECT_FALSE(geometry.Layout().hasColors);
        }
        resources.Cleanup();
        EXPECT_FALSE(resources.IsInitialized());
        EXPECT_FALSE(resources.AreMeshesLoaded());
        EXPECT_FALSE(resources.IsGeometryReady());
        for (auto model : models)
            EXPECT_THROW(resources.GetGeometry(model).GetGpuGeometry(), std::logic_error);
    }
    EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST_F(VideoStartupTest, EnemyPassUsesGlbWindingAndRestoresFollowingPassState)
{
    ResourceManager resources;
    ASSERT_TRUE(resources.Initialize());
    EnemyTankRendererImpl renderer(&resources);
    ASSERT_TRUE(renderer.Initialize());
    glFrontFace(GL_CW);
    glEnable(GL_BLEND);
    glDepthMask(GL_FALSE);
    renderer.SetupRenderState();
    GLint winding = 0;
    GLboolean depthWrite = GL_FALSE;
    glGetIntegerv(GL_FRONT_FACE, &winding);
    glGetBooleanv(GL_DEPTH_WRITEMASK, &depthWrite);
    EXPECT_EQ(winding, GL_CCW);
    EXPECT_TRUE(glIsEnabled(GL_CULL_FACE));
    EXPECT_TRUE(glIsEnabled(GL_DEPTH_TEST));
    EXPECT_TRUE(depthWrite);
    EXPECT_FALSE(glIsEnabled(GL_BLEND));
    TankRenderData enemy;
    enemy.alive = true;
    enemy.isPlayer = false;
    EXPECT_NO_THROW(renderer.Render(enemy));
    renderer.CleanupRenderState();
    glGetIntegerv(GL_FRONT_FACE, &winding);
    EXPECT_EQ(winding, GL_CW);
    // Empty enemy passes must restore state too.
    renderer.SetupRenderState();
    renderer.CleanupRenderState();
    glGetIntegerv(GL_FRONT_FACE, &winding);
    EXPECT_EQ(winding, GL_CW);
    renderer.Cleanup();
    resources.Cleanup();
    EXPECT_EQ(glGetError(), static_cast<GLenum>(GL_NO_ERROR));
}
