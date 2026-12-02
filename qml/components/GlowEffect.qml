// GlowEffect: soft accent-colored halo for layer.effect on hero items (disc, big cover, wavy
// progress). Strength comes from the theme's "glow" token.
import QtQuick
import QtQuick.Effects

MultiEffect {
    shadowEnabled: true
    shadowColor: Theme.accent
    shadowOpacity: Theme.glow
    shadowBlur: 1.0
    blurMax: 48
    shadowHorizontalOffset: 0
    shadowVerticalOffset: 0
    autoPaddingEnabled: true
}
