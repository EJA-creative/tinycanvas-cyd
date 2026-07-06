# Google Drive Apps Script Receiver

Create a Google Apps Script web app with this code, then deploy it as a web app.

Deployment settings:

- Execute as: `Me`
- Who has access: `Anyone`

Use the resulting `/exec` URL in `TinyCanvas_CYD/secrets.h`.

```javascript
const UPLOAD_TOKEN = "replace-with-a-long-private-token";
const FOLDER_ID = "replace-with-your-google-drive-folder-id";

function doPost(e) {
  try {
    const body = JSON.parse(e.postData.contents);

    if (body.token !== UPLOAD_TOKEN) {
      return json({ ok: false, error: "bad token" });
    }

    const filename = cleanFilename(body.filename || "cyd-drawing.bmp");
    const mimeType = body.mimeType || "image/bmp";
    const bytes = Utilities.base64Decode(body.data);
    const blob = Utilities.newBlob(bytes, mimeType, filename);
    const folder = DriveApp.getFolderById(FOLDER_ID);
    const file = folder.createFile(blob);

    return json({
      ok: true,
      name: file.getName(),
      url: file.getUrl(),
      id: file.getId()
    });
  } catch (err) {
    return json({ ok: false, error: String(err) });
  }
}

function doGet() {
  return json({ ok: true, message: "TinyCanvas CYD receiver is running" });
}

function cleanFilename(name) {
  return String(name).replace(/[\\/:*?"<>|]/g, "_").slice(0, 80);
}

function json(obj) {
  return ContentService
    .createTextOutput(JSON.stringify(obj))
    .setMimeType(ContentService.MimeType.JSON);
}
```

Google may show an "unverified app" warning for your private script. For a personal-only project, continue through `Advanced` after confirming the script is the one you created.
