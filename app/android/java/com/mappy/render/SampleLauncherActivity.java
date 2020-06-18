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

package com.mappy.render;

import android.content.Intent;
import android.os.Bundle;
import android.support.v7.app.AppCompatActivity;
import android.widget.Toast;

import java.io.File;

public class SampleLauncherActivity extends AppCompatActivity {

    @Override
    protected void onCreate(Bundle savedInstanceState)
    {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_main);

        // load our samples library
        // nb. native_lib_name is defined in strings.xml
        if (loadNativeLibrary(getResources().getString(R.string.native_lib_name)))
        {
            // make some kind of function call as a test
            File external_files_dir = getExternalFilesDir("");
            File temp_files_dir = getCacheDir();

            initFilePath(external_files_dir.toString(), temp_files_dir.toString());

            // tbh it isn't really clear what this does, but...
            // - we do have NativeSampleActivity in this folder
            // - ANativeActivity_onCreate exists in android_native_app_glue.c
            //   and looking vulkan_samples, it seems that had gone
            //   android_main <- android_app_entry <- android_app_create <- ANativeActivity_onCreate
            Intent intent = new Intent(SampleLauncherActivity.this,
                    NativeSampleActivity.class);
            startActivity(intent);
        }
    }

    private boolean loadNativeLibrary(String native_lib_name) {
        boolean status = true;

        try {
            System.loadLibrary(native_lib_name);
        } catch (UnsatisfiedLinkError e) {
            Toast
                .makeText(getApplicationContext(),
                          "Native code library failed to load.",
                          Toast.LENGTH_SHORT)
                .show();

            status = false;
        }

        return status;
    }

    private native void initFilePath(String external_dir, String temp_path);
}
