package com.ridecast.gpssender.navigation.v13
/** ORS directions instruction codes mapped to existing NAV1 wire values. */
object OrsManeuver {
    fun turn(type:Int):Int=when(type){0,2->2;1,3->3;4,12->6;5,13->7;6,11->1;7,8->5;9->4;10->8;else->1}
}
