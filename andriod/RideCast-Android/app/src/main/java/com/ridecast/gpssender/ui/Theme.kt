package com.ridecast.gpssender.ui

import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

val Night = Color(0xFF06111C)
val Panel = Color(0xFF0E2030)
val Outline = Color(0xFF284657)
val Cyan = Color(0xFF00E5ED)
val Green = Color(0xFF32E88B)
val Amber = Color(0xFFFFBD66)
val Red = Color(0xFFFF6473)
val Muted = Color(0xFF9AB2C7)
private val colors = darkColorScheme(primary=Cyan,onPrimary=Night,secondary=Green,background=Night,onBackground=Color(0xFFF1F7FF),surface=Panel,onSurface=Color(0xFFF1F7FF),surfaceVariant=Color(0xFF14293B),onSurfaceVariant=Muted,outline=Outline,error=Red)
@Composable fun RideCastTheme(content: @Composable () -> Unit) { MaterialTheme(colorScheme=colors,content=content) }
