package com.ridecast.gpssender.ui

import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

// Navyantra Tech: colors adapted from the supplied electronics post.
val Navy = Color(0xFF081A35)
val Cream = Color(0xFFFFFBF0)
val Panel = Color(0xFFFFFFFF)
val Outline = Color(0xFFD9D4C8)
val Orange = Color(0xFFEC5B13)
val BurntOrange = Color(0xFFB83D00) // readable on white; white text on buttons
val Yellow = Color(0xFFFFD34F)
val Green = Color(0xFF18753C)
val Amber = Color(0xFF875500)
val Red = Color(0xFFB92328)
val Muted = Color(0xFF526174)
val NavMuted = Color(0xFFD0D9E7)
val Ink = Color(0xFF14243B)
private val colors = lightColorScheme(
    primary=BurntOrange, onPrimary=Color.White,
    primaryContainer=Color(0xFFFFE1C9), onPrimaryContainer=Navy,
    secondary=Navy, onSecondary=Color.White,
    secondaryContainer=Color(0xFFFFE8A0), onSecondaryContainer=Navy,
    tertiary=Green, onTertiary=Color.White,
    background=Cream, onBackground=Ink, surface=Panel, onSurface=Ink,
    surfaceVariant=Color(0xFFF3EEE2), onSurfaceVariant=Muted,
    outline=Outline, error=Red, onError=Color.White
)
@Composable fun RideCastTheme(content: @Composable () -> Unit) {
    MaterialTheme(colorScheme=colors, content=content)
}
