#include <Geode/Geode.hpp>
#include <Geode/modify/CCTouchDispatcher.hpp>
#include <Geode/modify/PauseLayer.hpp>

using namespace geode::prelude;

class TapCircle : public CCNode {
protected:
	CCDrawNode* m_draw = nullptr;
	float m_time = 0.f;
	float m_duration = 0.35f;
	float m_radius = 30.f;
	float m_stroke = 1.f;
	float m_opacity = 1.f;
	bool m_fill = false;
	ccColor3B m_color = { 255, 255, 255 };

	bool init() {
		if (!CCNode::init()) return false;

		auto mod = Mod::get();
		m_fill = mod->getSettingValue<bool>("fill");
		m_radius = 30.f * static_cast<float>(mod->getSettingValue<double>("tap-scale"));
		m_stroke = static_cast<float>(mod->getSettingValue<double>("outline-stroke"));
		m_opacity = static_cast<float>(mod->getSettingValue<int64_t>("tap-opacity")) / 100.f;
		m_color = mod->getSettingValue<ccColor3B>("tap-color");

		m_draw = CCDrawNode::create();
		this->addChild(m_draw);
		this->scheduleUpdate();
		this->update(0.f);
		return true;
	}

public:
	static TapCircle* create() {
		auto ret = new TapCircle();
		if (ret->init()) {
			ret->autorelease();
			return ret;
		}
		delete ret;
		return nullptr;
	}

	void update(float dt) override {
		m_time += dt;
		if (m_time >= m_duration) {
			this->unscheduleUpdate();
			this->removeFromParentAndCleanup(true);
			return;
		}

		float p = m_time / m_duration;
		float ease = 1.f - (1.f - p) * (1.f - p);
		float radius = m_radius * (0.5f + 0.5f * ease);
		float alpha = m_opacity * (1.f - p);

		ccColor4F line = { m_color.r / 255.f, m_color.g / 255.f, m_color.b / 255.f, alpha };
		ccColor4F fill = m_fill
			? ccColor4F{ line.r, line.g, line.b, alpha * 0.4f }
			: ccColor4F{ 0.f, 0.f, 0.f, 0.f };

		m_draw->clear();
		m_draw->drawCircle({ 0.f, 0.f }, radius, fill, m_stroke, line, 48);
	}
};

class $modify(TapDispatcher, CCTouchDispatcher) {
	void touches(CCSet* touches, CCEvent* event, unsigned int type) {
		CCTouchDispatcher::touches(touches, event, type);

		if (type != CCTOUCHBEGAN) return;

		auto scene = CCDirector::sharedDirector()->getRunningScene();
		if (!scene) return;

		for (auto it = touches->begin(); it != touches->end(); ++it) {
			auto touch = static_cast<CCTouch*>(*it);
			if (auto circle = TapCircle::create()) {
				circle->setPosition(touch->getLocation());
				scene->addChild(circle, 100000);
			}
		}
	}
};

class $modify(TapPauseLayer, PauseLayer) {
	void customSetup() {
		PauseLayer::customSetup();

		auto menu = typeinfo_cast<CCMenu*>(this->getChildByID("left-button-menu"));

		// Jika menu kiri belum ada (tidak ada mod lain / Node IDs), buat sendiri
		if (!menu) {
			auto winSize = CCDirector::sharedDirector()->getWinSize();
			menu = CCMenu::create();
			menu->setID("left-button-menu");
			menu->setContentSize({ 50.f, winSize.height - 40.f });
			menu->setPosition({ 30.f, winSize.height / 2.f });
			menu->setLayout(
				ColumnLayout::create()
					->setAxisReverse(true)
					->setAxisAlignment(AxisAlignment::End)
					->setGap(6.f)
			);
			this->addChild(menu);
		}

		auto label = CCLabelBMFont::create("Tap", "bigFont.fnt");
		auto spr = CircleButtonSprite::create(
			label, CircleBaseColor::Green, CircleBaseSize::Medium
		);
		auto btn = CCMenuItemSpriteExtra::create(
			spr, this, menu_selector(TapPauseLayer::onTapSettings)
		);
		btn->setID("mobile-show-taps-button"_spr);

		// Ditaruh paling akhir, jadi muncul di bawah tombol mod lain
		menu->addChild(btn);
		menu->updateLayout();
	}

	void onTapSettings(CCObject*) {
		openSettingsPopup(Mod::get());
	}
};
