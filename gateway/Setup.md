# HushHub - Raspberry Pi 5 MQTT Deployment

# 1. Update package information
sudo apt update

# 2. Install MQTT broker and client tools
sudo apt install -y mosquitto mosquitto-clients

# 3. Enable Mosquitto on startup
sudo systemctl enable mosquitto

# 4. Start Mosquitto
sudo systemctl start mosquitto

# 5. Check broker status
sudo systemctl status mosquitto

# 6. Identify Raspberry Pi IP address
hostname -I

# 7. Apply TLS, authentication and ACL configuration
# Configuration and certificates supplied by Security Lead

# 8. Restart broker after security configuration
sudo systemctl restart mosquitto

# 9. Verify MQTT TLS listener on port 8883
sudo ss -ltnp | grep 8883

# 10. Check broker logs
sudo journalctl -u mosquitto -n 50
 
