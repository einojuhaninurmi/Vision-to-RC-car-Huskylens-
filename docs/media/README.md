# Project photos and demo video

The main [README](../../README.md#project-gallery) already has three photo
slots, English alt text/captions and a demo-video section. The photos and video
URL have not been added yet.

## Photo filenames

Upload the actual photos into this directory using these exact filenames:

| File | Photo | Prepared caption |
| --- | --- | --- |
| `robot-overview.jpg` | Overview of the complete robot car | Our Sähköpaja robot car: HuskyLens target tracking, separate camera and drive controllers, GPS-based position estimates, LoRa communication and an independent FPV video link in one project. |
| `competition-certificate.jpg` | Competition certificate | The certificate from the Sähköpaja competition, which we won with this robot car. |
| `team-photo.jpg` | Photo of the two teammates | The two of us behind the project, from building the robot and connecting its electronics to writing, testing and demonstrating the software. |

If a photo is a PNG or another image format, keep its actual extension and
update the corresponding README image path. Renaming a file extension does not
convert the image.

## Add the photos on GitHub

1. Open this `docs/media` directory in GitHub, choose **Add file -> Upload files**
   and upload the three photos.
2. Edit the repository's main `README.md`.
3. Under each photo heading, remove the italic “photo to be added” line and
   replace it with the image line already prepared inside the HTML comment.
   Remove that comment, including its `<!--` and `-->` markers.
4. Keep the existing caption below the image, then use **Preview** to check it
   before committing.

The image lines to activate are:

```markdown
![Overview of our Sähköpaja robot car](docs/media/robot-overview.jpg)
![Certificate from the Sähköpaja competition](docs/media/competition-certificate.jpg)
![The two teammates behind the robot car project](docs/media/team-photo.jpg)
```

These paths are relative to the repository's main README.

## Add the demo video

Upload or host the demonstration video, for example on YouTube. In the main
README's **Demo video** section, replace the “video link to be added” line with:

```markdown
[Watch the full project demonstration](REPLACE_WITH_DEMO_VIDEO_URL)
```

Replace `REPLACE_WITH_DEMO_VIDEO_URL` with the actual shareable URL and remove
the accompanying HTML comment. Keep the prepared video caption below the link.

Until the real media are available, the main README displays text placeholders.
The future image paths and video URL token are inside comments so visitors do
not see broken images or a nonfunctional video link.
