const puppeteer = require("puppeteer");

(async () => {
  const browser = await puppeteer.launch({
    headless: true,
    args: ['--no-sandbox', '--disable-setuid-sandbox'],
  });

  const page = await browser.newPage();
  try {
    for (let i = 0; i < 10; i++) {
      try {
        await page.goto("http://vehicleview:8081/recordings", { waitUntil: 'domcontentloaded', timeout: 5000 });
        break;
      } catch (e) {
        console.log(`[${i + 1}/10] VehicleView not up yet, retrying...`);
        await new Promise(resolve => setTimeout(resolve, 2000));
      }
    }

    const buttons = await page.$$('#playFile');
    if (buttons.length > 0) {
      await buttons[0].click();
      console.log("Clicked first play button.");
      await page.waitForTimeout(5000);
    } else {
      console.log("No play button found.");
    }
  } catch (error) {
    console.error("Failed to interact with vehicleview:", error);
  } finally {
    await browser.close();
  }
})();
