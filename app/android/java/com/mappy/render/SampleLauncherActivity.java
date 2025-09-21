/* Copyright (c) 2019, Arm Limited and Contributors
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Licensed under the Apache License, Version 2.0 the "License";
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
// search ANDROID_30 for code to enable if running with SDK > 29

package com.mappy.render;

import android.Manifest;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.content.pm.PackageManager;
import android.graphics.Point;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import androidx.annotation.NonNull;
import com.google.android.material.tabs.TabLayout; // was moved to views/SampleListView.java
import androidx.core.app.ActivityCompat;    // was moved to model/Permissions.java
import androidx.core.content.ContextCompat; // was moved to model/Permissions.java
import androidx.core.content.ContextCompat; // was moved to model/Permissions.java
import androidx.appcompat.app.AppCompatActivity;
import androidx.appcompat.widget.Toolbar;
import androidx.core.graphics.Insets;
import androidx.core.view.ViewCompat;
import androidx.core.view.WindowInsetsCompat;

import android.os.Environment;
import android.provider.Settings;
import android.view.Display;
import android.view.Menu;
import android.view.MenuItem;
import android.view.View;
import android.widget.AdapterView;
import android.widget.Button;
import android.widget.ListView;
import android.widget.TextView;
import android.widget.Toast;
import android.util.Log;

import java.io.File;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.regex.Pattern;

public class SampleLauncherActivity extends AppCompatActivity
{
    private static final int RC_READ_EXTERNAL_STORAGE = 1;
    private static final int RC_WRITE_EXTERNAL_STORAGE = 2;
    private Button buttonPermissions;
    private TextView textPermissions;

    private ListView listView;

    private Option[] options;

    @Override
    protected void onCreate(Bundle savedInstanceState)
    {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_main);

        Toolbar toolbar = (Toolbar) findViewById(R.id.toolbar);
        setSupportActionBar(toolbar);

        listView = findViewById(R.id.sample_list);

        // setup callback to get cutout size
        // there are fancier ways to do this, but this works in fairly early android versions
        //
        // previous solution was to use ANativeWindow_getHeight(), which gets the display resolution,
        // then on the first frame in present, we get the size and find the cutout size has been
        // subtracted, so we need to RecreateSwapChain() - causing a reAttach()
        View decorView = this.getWindow().getDecorView();
        ViewCompat.setOnApplyWindowInsetsListener(decorView,
                // listener is a lambda: WindowInsetsCompat onApplyWindowInsets(View v, WindowInsetsCompat insets);
                (v, insetsCompat) ->
                {
                    // full screen solution
                    int insetFlags =
                        WindowInsetsCompat.Type.systemBars() |
                        WindowInsetsCompat.Type.displayCutout();
                    Insets insets = insetsCompat.getInsets(insetFlags);

                    /* get display size
                    // display.getSize() returns current size (with systemBars() removed)
                    // display.getRealSize() returns actual display size;
                    Display display = getWindowManager().getDefaultDisplay();
                    Point size = new Point();
                    display.getRealSize(size);
                    size.y -= cutout.top;
                    size.y -= cutout.bottom;
                    */

                    // pass expected dimensions to native code
                    setInsets(insets.top, insets.bottom);

                    return insetsCompat;
                }
        );

        // request permissions
        buttonPermissions = findViewById(R.id.button_permissions);
        buttonPermissions.setOnClickListener(new View.OnClickListener()
        {
            public void onClick(View v)
            {
                checkPermissions();
            }
        });
        textPermissions = findViewById(R.id.text_permissions);
        checkPermissions();
    }

    private void timeToGetMoving()
    {
        // load our samples library (nb. native_lib_name is defined in strings.xml)
        if (loadNativeLibrary(getResources().getString(R.string.native_lib_name))) {
            // set paths
            File external_files_dir = getExternalFilesDir("");
            File temp_files_dir = getCacheDir();

            /*
            // ANDROID_30: butcher externalFilesDir
            // also requires android_package.cmake path changed from /sdcard/ to /sdcard/Android/data/
            if (Build.VERSION.SDK_INT > Build.VERSION_CODES.Q) {
                if (external_files_dir != null && temp_files_dir != null) {
                    // User no longer has permissions to access applications' storage, save files in
                    // top level (shared) external storage directory
                    String shared_storage = external_files_dir.getPath().split(Pattern.quote("Android"))[0];
                    external_files_dir = new File(shared_storage, getPackageName() + "/files");
                }
            }
             */

            initFilePath(external_files_dir.toString(), temp_files_dir.toString());

            Toolbar toolbar = findViewById(R.id.toolbar);
            setSupportActionBar(toolbar);

            // populate menu
            Menu menu = toolbar.getMenu();
            options = getOptions();

            // grab samples
            List<Sample> sampleList = Arrays.asList(getSamples());

            // tbh it isn't really clear what this does, but...
            // - we do have NativeSampleActivity in this folder
            // - ANativeActivity_onCreate exists in android_native_app_glue.c
            //   and looking vulkan_samples, it seems that had gone
            //   android_main <- android_app_entry <- android_app_create <- ANativeActivity_onCreate
            /*Intent intent = new Intent(SampleLauncherActivity.this,
                    NativeSampleActivity.class);
            startActivity(intent);*/



            // populate ListView and set callback
            ListView listView = findViewById(R.id.sample_list);
            SampleArrayAdapter sampleArrayAdapter = new SampleArrayAdapter(this, sampleList);
            listView.setAdapter(sampleArrayAdapter);
            listView.setOnItemClickListener(
                    new AdapterView.OnItemClickListener()
                    {
                        public void onItemClick(AdapterView<?> parent, View view, int position, long id)
                        {
                            SampleLauncherActivity.this.runSample(parent, view, position);
                        }
                    });
        }
    }

    @Override
    public boolean onCreateOptionsMenu(Menu menu)
    {
        super.onCreateOptionsMenu(menu);
        getMenuInflater().inflate(R.menu.main_menu, menu);
        return true;
    }

    @Override
    public boolean onPrepareOptionsMenu(Menu menu)
    {
        super.onPrepareOptionsMenu(menu);

        menu.clear();

        if (options != null)
        {
            int index = 0;
            for (Option option : options)
            {
                MenuItem item = menu.add(0, Menu.FIRST + index++, Menu.NONE, option.text);
                item.setCheckable(true);
                item.setChecked(option.state);
            }
        }

        return true;
    }

    @Override
    public boolean onOptionsItemSelected(MenuItem item)
    {
        int optionID = item.getItemId() - Menu.FIRST;
        if (optionID >= 0 && optionID < (int)options.length )
        {
            options[optionID].state = !item.isChecked();
            item.setChecked(options[optionID].state);
            return true;
        }

        return super.onOptionsItemSelected(item);
    }

    // >> permissions
    private void checkPermissions()
    {
        if (ContextCompat.checkSelfPermission(this, Manifest.permission.WRITE_EXTERNAL_STORAGE) != PackageManager.PERMISSION_GRANTED)
        {
            ActivityCompat.requestPermissions(SampleLauncherActivity.this, new String[]{Manifest.permission.WRITE_EXTERNAL_STORAGE}, RC_WRITE_EXTERNAL_STORAGE);
        }
        else if (ContextCompat.checkSelfPermission(this, Manifest.permission.READ_EXTERNAL_STORAGE) != PackageManager.PERMISSION_GRANTED)
        {
            ActivityCompat.requestPermissions(SampleLauncherActivity.this, new String[]{Manifest.permission.READ_EXTERNAL_STORAGE}, RC_READ_EXTERNAL_STORAGE);
        }
        /* ANDROID_30: request additional 'external storage' permission
        else if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R && !Environment.isExternalStorageManager())
        {
            // Prompt the user to "Allow access to all files"
            Intent intent = new Intent();
            intent.setAction(Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION);
            Uri uri = Uri.fromParts("package", this.getPackageName(), null);
            intent.setData(uri);
            startActivity(intent);

            // the sequencing of this is wrong, but it'll do for now
            // we should hook something like onResume() to call checkPermissions() again, but i'm this is causing reentrancy hell
            showSamples();
        }
        */
        else
        {
            // we're done!
            showSamples();
        }
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, @NonNull String[] permissions, @NonNull int[] grantResults)
    {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);

        switch (requestCode)
        {
            case RC_WRITE_EXTERNAL_STORAGE:
            {
                // If request is cancelled, the result arrays are empty.
                if (grantResults.length > 0 && grantResults[0] != PackageManager.PERMISSION_GRANTED)
                {
                    showPermissionsMessage();
                    break;
                }
                // falls through, i've forgotten if this is intentional or not ;P
            }
            case RC_READ_EXTERNAL_STORAGE:
            {
                if (grantResults.length > 0 && grantResults[0] != PackageManager.PERMISSION_GRANTED)
                {
                    showPermissionsMessage();
                    break;
                }
                // falls through, i've forgotten if this is intentional or not ;P
            }
            default:
                // we need several permissions, so rely on checkPermissions() to check they
                // are all satisfied before showSamples() is called
                checkPermissions();
        }
    }

    public void showPermissionsMessage()
    {
        textPermissions.setVisibility(View.VISIBLE);
        buttonPermissions.setVisibility(View.VISIBLE);

        listView.setVisibility(View.INVISIBLE);
    }

    public void showSamples()
    {
        textPermissions.setVisibility(View.INVISIBLE);
        buttonPermissions.setVisibility(View.INVISIBLE);

        listView.setVisibility(View.VISIBLE);

        // ok, we're happy - begin
        timeToGetMoving();
    }
    // <<

    private boolean loadNativeLibrary(String native_lib_name)
    {
        boolean status = true;

        try
        {
            System.loadLibrary(native_lib_name);
        }
        catch (UnsatisfiedLinkError e)
        {
            String error = "Native code library '" + native_lib_name + "' failed to load:\n" + e.toString();
            Log.d("plap", error);
            Toast
                .makeText(getApplicationContext(),
                          error,
                          Toast.LENGTH_LONG)
                .show();

            status = false;
        }

        return status;
    }

    private void runSample(AdapterView<?> parent, View view, int position)
    {
        String sampleId = ((Sample)parent.getItemAtPosition(position)).getId();

        // build args
        boolean windowed = false;
        List<String> args = new ArrayList<>();
        args.add("--sample");
        args.add(sampleId);
        for(Option option : options)
        {
            if (option.arg.equals("windowed"))
                windowed = option.state;
            if (option.state)
                args.add("--" + option.arg);
        }
        setArguments(args);

        // launch activity
        Intent intent = new Intent(
                SampleLauncherActivity.this,
                NativeSampleActivity.class);
        intent.putExtra("windowed", windowed);
        startActivity(intent);
    }

    private void setArguments(List<String> args)
    {
        String[] argArray = new String[args.size()];
        sendArguments(args.toArray(argArray));
        args.clear();
    }

    private native void initFilePath(String external_dir, String temp_path);
    private native void setInsets(int borderTop, int borderBot);
    private native Option[] getOptions();
    private native Sample[] getSamples();
    private native void sendArguments(String[] args);
}
