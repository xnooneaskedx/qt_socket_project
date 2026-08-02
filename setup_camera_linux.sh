#!/bin/bash

echo "🐧 Linux Camera Setup for Qt Socket Project"
echo "============================================="

# Check if running as root
if [ "$EUID" -eq 0 ]; then
    echo "❌ Please don't run as root. Run as normal user instead."
    exit 1
fi

# 1. Check camera hardware
echo "1. Checking camera hardware..."
if command -v lsusb >/dev/null 2>&1; then
    echo "USB cameras found:"
    lsusb | grep -i -E "(camera|video|webcam)" || echo "No USB cameras detected"
else
    echo "Installing usbutils..."
    sudo apt update && sudo apt install -y usbutils
fi

# 2. Check video devices
echo ""
echo "2. Checking video devices..."
if ls /dev/video* >/dev/null 2>&1; then
    echo "Video devices found:"
    ls -la /dev/video*
else
    echo "❌ No video devices found in /dev/"
    echo "Please check if camera is connected and recognized by system"
fi

# 3. Check user permissions
echo ""
echo "3. Checking user permissions..."
if groups $USER | grep -q video; then
    echo "✅ User $USER is in video group"
else
    echo "⚠️  Adding user $USER to video group..."
    sudo usermod -a -G video $USER
    echo "✅ User added to video group. You need to log out and log in again for changes to take effect."
fi

# 4. Install required packages
echo ""
echo "4. Installing required packages..."
sudo apt update
sudo apt install -y \
    v4l-utils \
    qt5-default \
    qtmultimedia5-dev \
    libqt5multimedia5 \
    libqt5multimedia5-plugins \
    cheese

# 5. Test camera with v4l2
echo ""
echo "5. Testing camera with v4l2-ctl..."
if command -v v4l2-ctl >/dev/null 2>&1; then
    echo "Available video devices:"
    v4l2-ctl --list-devices
    
    if ls /dev/video* >/dev/null 2>&1; then
        echo ""
        echo "Testing first video device:"
        v4l2-ctl -d /dev/video0 --list-formats-ext 2>/dev/null || echo "Could not query video0"
    fi
else
    echo "❌ v4l2-ctl not found"
fi

# 6. Set temporary permissions
echo ""
echo "6. Setting temporary camera permissions..."
if ls /dev/video* >/dev/null 2>&1; then
    for device in /dev/video*; do
        sudo chmod 666 "$device"
        echo "Set permissions for $device"
    done
fi

# 7. Test with cheese (optional)
echo ""
echo "7. You can test camera with: cheese"
echo "   Or compile and run the Qt project"

echo ""
echo "🎯 Setup complete! Now try running your Qt application."
echo ""
echo "If camera still doesn't work:"
echo "1. Reboot your system"
echo "2. Try: sudo chmod 666 /dev/video0"
echo "3. Check dmesg | grep video for kernel messages"