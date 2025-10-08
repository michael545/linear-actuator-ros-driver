#!/bin/bash
# setup_pwm_service.sh - Creates a systemd service for automatic PWM setup

echo "Creating systemd service for automatic PWM setup..."

# Create the service script
sudo tee /usr/local/bin/setup-actuator-pwm.sh > /dev/null << 'EOF'
#!/bin/bash
# Wait for PWM chip to be available
sleep 2

# Export PWM channels if they don't exist
if [ ! -d "/sys/class/pwm/pwmchip0/pwm0" ]; then
    echo 0 > /sys/class/pwm/pwmchip0/export 2>/dev/null || true
fi

if [ ! -d "/sys/class/pwm/pwmchip0/pwm1" ]; then
    echo 1 > /sys/class/pwm/pwmchip0/export 2>/dev/null || true
fi

# Set permissions for PWM channel files
chmod 666 /sys/class/pwm/pwmchip0/pwm*/period 2>/dev/null || true
chmod 666 /sys/class/pwm/pwmchip0/pwm*/duty_cycle 2>/dev/null || true
chmod 666 /sys/class/pwm/pwmchip0/pwm*/enable 2>/dev/null || true
chmod 666 /sys/class/pwm/pwmchip0/pwm*/polarity 2>/dev/null || true

echo "PWM setup completed at $(date)"
EOF

# Make the script executable
sudo chmod +x /usr/local/bin/setup-actuator-pwm.sh

# Create the systemd service
sudo tee /etc/systemd/system/actuator-pwm-setup.service > /dev/null << 'EOF'
[Unit]
Description=Setup PWM permissions for actuator controller
After=multi-user.target
Wants=multi-user.target

[Service]
Type=oneshot
ExecStart=/usr/local/bin/setup-actuator-pwm.sh
RemainAfterExit=yes
StandardOutput=journal
StandardError=journal

[Install]
WantedBy=multi-user.target
EOF

# Enable and start the service
sudo systemctl daemon-reload
sudo systemctl enable actuator-pwm-setup.service

echo "Service created and enabled!"
echo "The PWM setup will now run automatically on each boot."
echo ""
echo "To test the service now, run:"
echo "  sudo systemctl start actuator-pwm-setup.service"
echo ""
echo "To check service status:"
echo "  sudo systemctl status actuator-pwm-setup.service"
