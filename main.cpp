#include <Geode/Geode.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/utils/file.hpp>
#include <sstream>

using namespace geode::prelude;

// Geometrize JSON: type 4 = rotated ellipse, data = [x, y, rx, ry, angleDeg]
static void importShapes(LevelEditorLayer* editor, std::filesystem::path const& path) {
    auto text = file::readString(path);
    if (!text) {
        FLAlertLayer::create("Error", "Can't read the file", "OK")->show();
        return;
    }
    auto parsed = matjson::parse(text.unwrap());
    if (!parsed || !parsed.unwrap().isArray()) {
        FLAlertLayer::create("Error", "Invalid JSON", "OK")->show();
        return;
    }
    auto json = parsed.unwrap();

    int circleId = (int)Mod::get()->getSettingValue<int64_t>("circle-id");
    float k = (float)Mod::get()->getSettingValue<double>("scale-factor");
    const float baseSize = 30.f; // circle object diameter at scale 1 (verify)

    // find canvas height for y flip (type 0 = background rect)
    float height = 0;
    for (auto& s : json.asArray().unwrap()) {
        if (s["type"].asInt().unwrapOr(-1) == 0) {
            height = (float)s["data"][3].asDouble().unwrapOr(0);
            break;
        }
    }

    std::ostringstream out;
    int count = 0;
    for (auto& s : json.asArray().unwrap()) {
        if (s["type"].asInt().unwrapOr(-1) != 4) continue;
        auto d = s["data"];
        float x = (float)d[0].asDouble().unwrapOr(0);
        float y = (float)d[1].asDouble().unwrapOr(0);
        float rx = (float)d[2].asDouble().unwrapOr(1);
        float ry = (float)d[3].asDouble().unwrapOr(1);
        float a = (float)d[4].asDouble().unwrapOr(0);

        out << "1," << circleId
            << ",2," << x * k
            << ",3," << (height - y) * k
            << ",6," << -a
            << ",128," << (2 * rx * k / baseSize)
            << ",129," << (2 * ry * k / baseSize)
            << ";";
        count++;
    }
    editor->createObjectsFromString(out.str(), true, true);
    FLAlertLayer::create("Done", fmt::format("Placed {} shapes", count), "OK")->show();
}

class $modify(GeoPauseLayer, EditorPauseLayer) {
    struct Fields {
        EventListener<Task<Result<std::filesystem::path>>> m_listener;
    };

    bool init(LevelEditorLayer* editor) {
        if (!EditorPauseLayer::init(editor)) return false;

        auto menu = CCMenu::create();
        auto btn = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Import JSON"), this, menu_selector(GeoPauseLayer::onImport)
        );
        menu->addChild(btn);
        menu->setPosition({70.f, 30.f});
        this->addChild(menu);
        return true;
    }

    void onImport(CCObject*) {
        m_fields->m_listener.bind([this](Task<Result<std::filesystem::path>>::Event* e) {
            if (auto res = e->getValue()) {
                if (res->isOk()) importShapes(m_editorLayer, res->unwrap());
            }
        });
        file::FilePickOptions opts;
        opts.filters.push_back({"JSON", {"*.json"}});
        m_fields->m_listener.setFilter(file::pick(file::PickMode::OpenFile, opts));
    }
};
