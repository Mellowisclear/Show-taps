#include <Geode/Geode.hpp>
#include <Geode/modify/CCTouchDispatcher.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/OverlayManager.hpp>
#include <algorithm>
#include <unordered_map>

using namespace geode::prelude;

// Lingkaran tap: tanpa animasi, tetap tampil selama jari menahan layar
class TapIndicator : public CCNode {
protected:
	bool init() {
		if (!CCNode::init()) return false;

		auto mod = Mod::get();
		bool fill = mod->getSettingValue<bool>("fill");
		float radius = 30.f * static_cast<float>(mod->getSettingValue<double>("tap-scale"));
		float stroke = static_cast<float>(mod->getSettingValue<double>("outline-stroke"));
		float opacity = static_cast<float>(mod->getSettingValue<int64_t>("tap-opacity")) / 100.f;
		auto color = mod->getSettingValue<ccColor3B>("tap-color");

		ccColor4F line = { color.r / 255.f, color.g / 255.f, color.b / 255.f, opacity };
		ccColor4F fillColor = fill
			? ccColor4F{ line.r, line.g, line.b, opacity * 0.4f }
			: ccColor4F{ 0.f, 0.f, 0.f, 0.f };

		auto draw = CCDrawNode::create();
		draw->drawCircle({ 0.f, 0.f }, radius, fillColor, stroke, line, 48);
		this->addChild(draw);
		return true;
	}

public:
	static TapIndicator* create() {
		auto ret = new TapIndicator();
		if (ret->init()) {
			ret->autorelease();
			return ret;
		}
		delete ret;
		return nullptr;
	}
};

// Logo "Tap" yang bisa digeser. Posisi awal: kiri bawah. Ketuk = buka pengaturan.
class TapLogo : public CCLayer {
protected:
	bool m_moved = false;
	CCPoint m_startTouch = { 0.f, 0.f };
	CCPoint m_grab = { 0.f, 0.f };
	float m_radius = 24.f;

	bool init() {
		if (!CCLayer::init()) return false;

		auto label = CCLabelBMFont::create("Tap", "bigFont.fnt");
		auto spr = CircleButtonSprite::create(
			label, CircleBaseColor::Green, CircleBaseSize::Medium
		);
		spr->setScale(0.8f);
		this->addChild(spr);

		auto mod = Mod::get();
		this->setPosition({
			mod->getSavedValue<float>("logo-x", 45.f),
			mod->getSavedValue<float>("logo-y", 45.f)
		});

		this->setTouchMode(kCCTouchesOneByOne);
		this->setTouchEnabled(true);
		this->scheduleUpdate();
		return true;
	}

	void registerWithTouchDispatcher() override {
		CCDirector::sharedDirector()->getTouchDispatcher()->addTargetedDelegate(this, -1000, true);
	}

	void savePosition() {
		auto pos = this->getPosition();
		Mod::get()->setSavedValue<float>("logo-x", pos.x);
		Mod::get()->setSavedValue<float>("logo-y", pos.y);
	}

public:
	static TapLogo* create() {
		auto ret = new TapLogo();
		if (ret->init()) {
			ret->autorelease();
			return ret;
		}
		delete ret;
		return nullptr;
	}

	void update(float dt) override {
		this->setVisible(Mod::get()->getSettingValue<bool>("show-logo"));
	}

	bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
		if (!this->isVisible()) return false;
		auto loc = touch->getLocation();
		if (ccpDistance(loc, this->getPosition()) > m_radius) return false;

		m_moved = false;
		m_startTouch = loc;
		m_grab = this->getPosition() - loc;
		return true;
	}

	void ccTouchMoved(CCTouch* touch, CCEvent*) override {
		auto loc = touch->getLocation();
		if (!m_moved && ccpDistance(loc, m_startTouch) > 8.f) m_moved = true;
		if (!m_moved) return;

		auto win = CCDirector::sharedDirector()->getWinSize();
		auto pos = loc + m_grab;
		pos.x = std::clamp(pos.x, m_radius, win.width - m_radius);
		pos.y = std::clamp(pos.y, m_radius, win.height - m_radius);
		this->setPosition(pos);
	}

	void ccTouchEnded(CCTouch*, CCEvent*) override {
		if (m_moved) {
			this->savePosition();
		} else {
			openSettingsPopup(Mod::get());
		}
	}

	void ccTouchCancelled(CCTouch*, CCEvent*) override {
		if (m_moved) this->savePosition();
	}
};

static std::unordered_map<int, Ref<TapIndicator>> s_taps;

class $modify(TapDispatcher, CCTouchDispatcher) {
	void touches(CCSet* touches, CCEvent* event, unsigned int type) {
		CCTouchDispatcher::touches(touches, event, type);

		auto overlay = OverlayManager::get();

		for (auto it = touches->begin(); it != touches->end(); ++it) {
			auto touch = static_cast<CCTouch*>(*it);
			int id = touch->getID();
			auto pos = touch->getLocation();
			auto found = s_taps.find(id);

			if (type == CCTOUCHBEGAN) {
				if (found != s_taps.end()) {
					found->second->removeFromParent();
					s_taps.erase(found);
				}
				if (auto circle = TapIndicator::create()) {
					circle->setPosition(pos);
					overlay->addChild(circle, 9000);
					s_taps[id] = circle;
				}
			} else if (type == CCTOUCHMOVED) {
				if (found != s_taps.end()) found->second->setPosition(pos);
			} else if (type == CCTOUCHENDED || type == CCTOUCHCANCELLED) {
				if (found != s_taps.end()) {
					found->second->removeFromParent();
					s_taps.erase(found);
				}
			}
		}
	}
};

// Buat logo sekali saja; OverlayManager membuatnya tetap ada di semua layar (termasuk di dalam level)
class $modify(TapMenuLayer, MenuLayer) {
	bool init() {
		if (!MenuLayer::init()) return false;

		static bool created = false;
		if (!created) {
			created = true;
			if (auto logo = TapLogo::create()) {
				OverlayManager::get()->addChild(logo, 10000);
			}
		}
		return true;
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
