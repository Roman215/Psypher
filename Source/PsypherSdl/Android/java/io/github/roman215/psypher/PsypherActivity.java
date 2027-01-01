package io.github.roman215.psypher;

import android.app.AlertDialog;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.provider.OpenableColumns;
import android.view.HapticFeedbackConstants;
import android.view.WindowManager;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import org.libsdl.app.SDLActivity;

/** The game's one activity: SDL's, with what the program asks of Android beside it. */
public class PsypherActivity extends SDLActivity {
	/** What the program is started with, for a check of it: am start -n ... --es arguments "-Seconds=25 -Profile=...". */
	@Override
	protected String[] getArguments() {
		Intent started = getIntent();
		String given = started != null ? started.getStringExtra("arguments") : null;
		return given == null || given.trim().isEmpty() ? new String[0] : given.trim().split("\\s+");
	}

	/** SDL's messages in the system's own dialog, whose text scrolls where the screen has no room for it. */
	@Override
	protected void messageboxCreateAndShow(Bundle message) {
		int[] numbers = message.getIntArray("buttonIds");
		String[] words = message.getStringArray("buttonTexts");
		int last = words.length - 1;
		AlertDialog.Builder shown = new AlertDialog.Builder(this, android.R.style.Theme_DeviceDefault_Dialog_Alert)
			.setTitle(message.getString("title"))
			.setMessage(message.getString("message"))
			.setCancelable(false)
			.setPositiveButton(words[0], (dialog, which) -> messageboxSelection[0] = numbers[0])
			.setOnDismissListener(dialog -> {
				synchronized (messageboxSelection) {
					messageboxSelection.notify();
				}
			});
		if (1 < last) {
			shown.setNeutralButton(words[1], (dialog, which) -> messageboxSelection[0] = numbers[1]);
		}
		if (0 < last) {
			shown.setNegativeButton(words[last], (dialog, which) -> messageboxSelection[0] = numbers[last]);
		}
		shown.show();
	}

	private String nameToSave = "";

	/** The name the next file to save is offered under (Kit/Dialogs.cpp). */
	public String nameFileToSave(String name) {
		nameToSave = name;
		return null;
	}

	/** SDL's file dialogs open on the Download folder, where files from a computer go, and offer a name for one to save. */
	@Override
	public void startActivityForResult(Intent asked, int request, Bundle options) {
		boolean saves = Intent.ACTION_CREATE_DOCUMENT.equals(asked.getAction());
		if (saves) {
			asked.putExtra(Intent.EXTRA_TITLE, nameToSave);
		}
		if (saves || Intent.ACTION_OPEN_DOCUMENT.equals(asked.getAction())) {
			asked.putExtra(DocumentsContract.EXTRA_INITIAL_URI, DocumentsContract.buildDocumentUri("com.android.externalstorage.documents", "primary:Download"));
		}
		super.startActivityForResult(asked, request, options);
	}

	/** A file the player has picked (Kit/SystemFiles.cpp). */
	public String nameOfPickedFile(String address) {
		try (Cursor found = getContentResolver().query(Uri.parse(address), new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
			return found != null && found.moveToFirst() ? found.getString(0) : null;
		}
	}

	/** It may be opened from now on, also when the game next starts. */
	public String keepPickedFile(String address) {
		try {
			getContentResolver().takePersistableUriPermission(Uri.parse(address), Intent.FLAG_GRANT_READ_URI_PERMISSION);
		} catch (SecurityException onlyNow) {
			android.util.Log.w("Psypher", "This file has to be picked again the next time: " + address);
		}
		return null;
	}

	public String forgetPickedFile(String address) {
		getContentResolver().releasePersistableUriPermission(Uri.parse(address), Intent.FLAG_GRANT_READ_URI_PERMISSION);
		return null;
	}

	/** A finger has landed on one of the game's own controls. */
	public void feelTouch() {
		runOnUiThread(() -> getWindow().getDecorView().performHapticFeedback(HapticFeedbackConstants.VIRTUAL_KEY));
	}

	/** The screen is to show so many pictures a second at most; 0 leaves it to the system. */
	public void askDisplayRate(int most) {
		runOnUiThread(() -> {
			WindowManager.LayoutParams wanted = getWindow().getAttributes();
			wanted.preferredRefreshRate = most;
			getWindow().setAttributes(wanted);
		});
	}

	/**
	 * What a web server answers (Kit/WebFetchAndroid.cpp): the status' two bytes, then the page; null for no answer, or one longer than most.
	 */
	public byte[] fetchWebPage(String address, String agent, String form, String formType, int seconds, int most) {
		HttpURLConnection connection = null;
		try {
			connection = (HttpURLConnection) new URL(address).openConnection();
			connection.setConnectTimeout(seconds * 1000);
			connection.setReadTimeout(seconds * 1000);
			connection.setUseCaches(false);
			connection.setRequestProperty("User-Agent", agent);
			if (!form.isEmpty()) {
				connection.setDoOutput(true);
				connection.setRequestProperty("Content-Type", formType);
				connection.getOutputStream().write(form.getBytes(StandardCharsets.UTF_8));
			}
			int status = connection.getResponseCode();
			ByteArrayOutputStream answer = new ByteArrayOutputStream();
			answer.write(status >> 8);
			answer.write(status);
			try (InputStream page = status < 400 ? connection.getInputStream() : connection.getErrorStream()) {
				byte[] piece = new byte[16384];
				for (int read; page != null && 0 <= (read = page.read(piece)); ) {
					if (most < answer.size() - 2 + read) {
						return null;
					}
					answer.write(piece, 0, read);
				}
			}
			return answer.toByteArray();
		} catch (IOException | RuntimeException noAnswer) {
			return null;
		} finally {
			if (connection != null) {
				connection.disconnect();
			}
		}
	}
}
