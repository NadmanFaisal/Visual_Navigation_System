from selenium import webdriver
from selenium.webdriver.chrome.options import Options
from selenium.webdriver.common.by import By
import time
import json

# Setup headless Chrome
options = Options()
options.add_argument("--headless")
options.add_argument("--no-sandbox")
options.add_argument("--disable-dev-shm-usage")

driver = webdriver.Chrome(options=options)
driver.set_window_size(1280, 720)

# Step 1: Directly open the recordings page
driver.get("http://vehicleview:8081/src/recordings")
time.sleep(3)  # Let the page fully load

# Step 2: Click the first available play button
try:
    play_buttons = driver.find_elements(By.ID, "playFile")
    if play_buttons:
        play_buttons[0].click()
        print("Clicked first play button.")
        time.sleep(5)  # Let the video start playing
    else:
        print("No video play buttons found.")
except Exception as e:
    print(f"Error finding or clicking play button: {e}")

driver.quit()
