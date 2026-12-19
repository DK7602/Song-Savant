# The Grabber Audio Cloud

Your own cloud for Song Savant, Groove Grabber, Koolaid Man, Sample Snagger and Key Compass, so you can work on a song
on the laptop and pick it up at home. It runs on your own Cloudflare account (the free plan covers it). The plan, in
plain words, is `docs/CLOUD-PLAN.md` in Song Savant.

What's here:
- `server/`: the cloud itself (a Cloudflare Worker, a D1 database for songs and kits, R2 storage for files).
- `client/grabber_cloud/`: the piece every app builds in to talk to it: the settings all your apps share on a
  computer, which apps you have ("only what you have"), sounds found by their drive and not its letter (your SanDisk
  works as E: at home and D: on the laptop), and the syncing itself (it works offline and catches up later).
- `client/tests/`: tests for that piece. `.github/workflows/cloud.yml`: tests everything on every change, then puts
  the cloud on Cloudflare.

## Setting it up (once, about 10 minutes)

1. **Turn on R2 in Cloudflare.** Sign in at dash.cloudflare.com, click **R2 Object Storage** on the left and follow
   the steps to turn it on. Cloudflare asks for a card even for the free amount (10 GB); you aren't charged unless you
   go over it, and the cloud keeps each account to 8 GB.
2. **Make a token** (a key that lets GitHub put the cloud on your account). Click your profile picture (top right) >
   **My Profile** > **API Tokens** > **Create Token**. Next to **Edit Cloudflare Workers**, click **Use template**.
   Under Permissions, click **+ Add more** and pick **Account**, **D1**, **Edit**. Make sure **Workers R2 Storage** is
   there too (Account, Workers R2 Storage, Edit; add it the same way if not). Click **Continue to summary**, then
   **Create Token**, and copy the token with its copy button. (Cloudflare shows it only once.)
3. **Find your account ID.** On the dashboard's home page the address is `dash.cloudflare.com/<account ID>/...`: the
   32 letters and numbers. (It's also under **Account ID** on the right of a Workers page, with a copy button.)
4. **Give them to GitHub.** In the Grabber-Audio-Cloud repository: **Settings** > **Secrets and variables** >
   **Actions** > **New repository secret**. Add `CLOUDFLARE_API_TOKEN` (the token) and `CLOUDFLARE_ACCOUNT_ID` (the
   account ID). Never paste them anywhere else.
5. **Run it.** **Actions** > **Grabber Audio Cloud** > **Run workflow**. The first run makes the database and the file
   storage, puts the cloud up and checks it. At the end it shows the cloud's address. If a step goes red, its message
   says what to fix.

After that, any change pushed to `main` is tested and put up by itself.
