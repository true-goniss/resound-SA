#pragma once

// activation state machine shared by the wheel and cassette player. It receives the resolved button state, ignoring keys, ini, or screen data
class KeyGesture
{
public:
	enum class Mode { Hold, Press, DoublePress, LongPress };

	void Configure(Mode mode, int doubleIntervalMs, int longPressMs) {
		mode_ = mode;
		doubleIntervalMs_ = doubleIntervalMs;
		longPressMs_ = longPressMs;
	}

	Mode GetMode() const { return mode_; }

	void Update(bool down, unsigned int nowMs) {
		justOpened_ = false;
		justClosed_ = false;

		switch (mode_) {
		case Mode::Hold:
			if (down != latch_) {
				latch_ = down;
				if (down) justOpened_ = true; else justClosed_ = true;
			}
			break;

		case Mode::Press:
			if (down && !prevDown_) Toggle();
			break;

		case Mode::DoublePress:
			if (down && !prevDown_) {
				if (lastPressMs_ && nowMs - lastPressMs_ <= (unsigned int)doubleIntervalMs_) {
					Toggle();
					lastPressMs_ = 0;   // pair consumed: a third press starts a fresh one
				}
				else {
					lastPressMs_ = nowMs;
				}
			}
			break;

		case Mode::LongPress:
			if (down && !prevDown_) {
				pressStartMs_ = nowMs;
				longFiredThisHold_ = false;
			}
			if (down && prevDown_ && !longFiredThisHold_
				&& nowMs - pressStartMs_ >= (unsigned int)longPressMs_) {
				longFiredThisHold_ = true;
				Toggle();
			}
			break;
		}

		prevDown_ = down;
	}

	bool ShouldShow() const { return mode_ == Mode::Hold ? prevDown_ : latch_; }

	// one-shot edges, consumed by the first read
	bool JustOpened() { bool v = justOpened_; justOpened_ = false; return v; }
	bool JustClosed() { bool v = justClosed_; justClosed_ = false; return v; }

	// external close ensures a latch clears; without it the panel pops back immediately
	void Reset() {
		latch_ = false;
		justOpened_ = false;
		justClosed_ = false;
		lastPressMs_ = 0;
		longFiredThisHold_ = false;
	}

private:

	void Toggle() {
		latch_ = !latch_;
		if (latch_) justOpened_ = true; else justClosed_ = true;
	}

	Mode mode_ = Mode::Hold;
	int doubleIntervalMs_ = 350;
	int longPressMs_ = 600;

	bool latch_ = false;
	bool prevDown_ = false;
	bool justOpened_ = false;
	bool justClosed_ = false;
	bool longFiredThisHold_ = false;
	unsigned int lastPressMs_ = 0;
	unsigned int pressStartMs_ = 0;
};
