.pragma library

function wireless(strength) {
    return strength > 75 ? "network-wireless-excellent"
         : strength > 50 ? "network-wireless-good"
         : strength > 25 ? "network-wireless-weak"
         : "network-wireless-very-weak"
}

function current(network) {
    if (!network.available || !network.online || network.type === 0)
        return "network-wireless-disconnected"
    return network.type === 2 ? "network-wired-connected" : wireless(network.strength)
}
