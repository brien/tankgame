// Run from runtime with an output prefix. Fixed poses exercise production renderers.
#include "App.h"
#include "rendering/PlayerTankRenderer.h"
#include "rendering/EnemyTankRendererImpl.h"
#include "rendering/ItemRenderer.h"
#include "rendering/RenderContext.h"
#include <fstream>
#include <vector>
int main(int argc, char** argv) {
    if (argc != 2) return 1;
    App app; SoundTask sound; VideoTask video; GraphicsTask graphics;
    app.soundTask = &sound; app.graphicsTask = &graphics;
    if (!video.Start()) return 2;
    graphics.resourceManager.reset(new ResourceManager);
    auto& resources = graphics.Resources();
    if (!resources.Initialize()) return 3;
    auto& context = RenderContext::Current();
    context.SetProjection(Matrix4::Perspective(45, 1, .1f, 100));
    context.SetView(Matrix4::LookAt(1.3f, 1.1f, 1.6f, 0, .1f, 0, 0, 1, 0));
    context.SetLighting(true);
    for (int frame = 0; frame < 4; ++frame) {
        glViewport(0, 0, 480, 480); glDisable(GL_SCISSOR_TEST);
        glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE);
        glEnable(GL_CULL_FACE); glCullFace(GL_BACK); glFrontFace(GL_CW);
        glClearColor(.03f, .04f, .07f, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        TankRenderData tank{};
        tank.primaryColor = Color(.2f, .5f, .8f); tank.secondaryColor = Color(.3f, .6f, .2f);
        tank.alive = true; tank.health = tank.maxHealth = 100;
        tank.charge = 100; tank.specialChargeCost = 50;
        tank.bodyRotation.y = 25; tank.turretRotation.y = 40;
        if (frame == 0 || frame == 3) {
            PlayerTankRenderer::RenderPlayerTank(tank, 0);
            if (frame == 3) PlayerTankRenderer::RenderPlayerEffects(tank, 0);
        } else if (frame == 1) {
            EnemyTankRendererImpl enemy(&resources);
            enemy.Initialize(); enemy.SetupRenderState(); enemy.Render(tank); enemy.Cleanup();
        } else {
            ItemRenderData item{}; item.visible = true; item.itemType = TankType::TYPE_RED;
            item.rotationY = 30;
            ItemRenderer items; items.RenderItems({item});
        }
        glFinish();
        if (glGetError() != GL_NO_ERROR) return 4;
        std::vector<unsigned char> pixels(480*480*3);
        glReadPixels(0, 0, 480, 480, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
        std::ofstream out(std::string(argv[1]) + "-" + std::to_string(frame) + ".ppm", std::ios::binary);
        out << "P6\n480 480\n255\n";
        for (int y=479; y>=0; --y) out.write(reinterpret_cast<char*>(pixels.data()+y*480*3), 480*3);
        if (!out) return 5;
    }
    resources.Cleanup(); graphics.resourceManager.reset(); video.Stop();
}
